#include "GpgEngine.h"
#include "agentconf.h"
#include "qmfstorepath.h"
#include "backupfile.h"
#include "mimeheader.h"
#include "icalendar.h"
#include <qmailnamespace.h>

#include <QtConcurrent>
#include <QVector>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>
#include <QRegExp>
#include <QVariantMap>
#include <QDateTime>
#include <QCryptographicHash>
#include <QSettings>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QDnsLookup>
#include <QHostAddress>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTimer>
#include <QProcess>
#include <QTextCodec>
#include <QLocalSocket>
#include <QThread>
#include <Accounts/Manager>
#include <Accounts/Account>
#include <Accounts/Service>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <QCoreApplication>
#include <QDebug>

// App version, injected by the spec %build (single source of truth). Included
// UNCONDITIONALLY so qmake records the dependency and make rebuilds this TU when
// the version changes (a #if __has_include guard hides the include from qmake's
// scanner → stale version baked into the cached .o). The header is generated in
// %build before qmake runs; a checked-in copy keeps non-spec builds working.
#include "sfmail_version.h"
#ifndef SFMAIL_VERSION
#  define SFMAIL_VERSION "dev"
#endif

// QMF (libqmfclient) — used only for the PGP/MIME send path. The receive path
// stays on Nemo.Email/QML; this is the one place we talk to QMF directly,
// because Nemo.Email cannot build/send raw multipart/encrypted messages.
#include <qmailmessage.h>
#include <qmailaccount.h>
#include <qmailfolder.h>
#include <qmailfolderkey.h>
#include <qmaildisconnected.h>
#include <qmailmessagekey.h>
#include <qmailstore.h>
#include <qmailserviceaction.h>
#include <qmailtimestamp.h>
#include <qmailaddress.h>

// GpgME++ / QGpgME — the official C++ and Qt bindings of the GnuPG library
// (no raw gpgme C API in this file). All OpenPGP operations go through them:
// in-memory data buffers, typed results, loopback passphrase provider via the
// PassphraseProvider interface; gpg is never invoked as a child process by
// this code. GPGME itself spawns the bundled gpg below as its engine — that
// is its architecture.
#include <gpgme++/context.h>
#include <gpgme++/data.h>
#include <gpgme++/key.h>
#include <gpgme++/global.h>
#include <gpgme++/gpgmepp_version.h>
#include <gpgme++/keylistresult.h>
#include <gpgme++/keygenerationresult.h>
#include <gpgme++/importresult.h>
#include <gpgme++/decryptionresult.h>
#include <gpgme++/verificationresult.h>
#include <gpgme++/signingresult.h>
#include <gpgme++/encryptionresult.h>
#include <gpgme++/interfaces/passphraseprovider.h>
#include <qgpgme/protocol.h>
#include <qgpgme/job.h>
#include <qgpgme/encryptjob.h>
#include <qgpgme/signencryptjob.h>
#include <qgpgme/signjob.h>
#include <qgpgme/decryptverifyjob.h>
#include <qgpgme/verifyopaquejob.h>
#include <qgpgme/importjob.h>
#include <qgpgme/keylistjob.h>
#include <gpg-error.h>   // GPG_ERR_* codes for the friendly error mapping
// The ONE raw-C GPGME call we still make: a GLOBAL engine-info bootstrap in the
// ctor. GpgME++ 1.18 exposes only a getter (GpgME::engineInfo), no global
// setter — and our bundled libgpgme has a compiled-in default gpg path
// (…-sfmail-pgp/bin/gpg, from the stack's --prefix) that does NOT exist at
// runtime (we relocate the bundle to …-sfmail/gpg). Without pinning the engine
// globally, checkEngine() fails and every fresh context/job inherits the broken
// default → decrypt fails, then crashes. Per-context overrides alone are not
// enough. This is library configuration, not a crypto operation.
#include <gpgme.h>
#include <locale.h>
#include <QRegularExpression>
#include <QUuid>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

// The bundled modern GnuPG stack, shipped under OUR OWN app prefix so the
// sandbox (which hides other apps' /usr/share/<app>) can see it.
// The GnuPG daemon pids, published for the host application's crash handler
// (a surviving agent blocks the next start from the app grid). Handed over as
// a property of the application object: the launcher loads the program with
// RTLD_LOCAL, so a symbol of the executable is not reachable from here, and
// the plugin must not depend on one anyway.
static void publishAgentPids(const QVariantList &pids)
{
    if (QCoreApplication *app = QCoreApplication::instance())
        app->setProperty("sfmailAgentPids", pids);
}

// Error text of a decrypt that was tried without a passphrase and found the
// key protected. Not shown to anyone: the reader page asks for the passphrase
// and tries again. Same marker in SmimeEngine.cpp and MessagePage.qml.
static const char kNeedPassphrase[] = "need-passphrase";
static const char *kStackBin = "/usr/share/harbour-sfmail/gpg/bin";
static const char *kGpg = "/usr/share/harbour-sfmail/gpg/bin/gpg";
static const char *kGpgsm = "/usr/share/harbour-sfmail/gpg/bin/gpgsm";
static const char *kLibDir = "/usr/share/harbour-sfmail/gpg/lib";
static const char *kAgent = "/usr/share/harbour-sfmail/gpg/bin/gpg-agent";
static const char *kGpgconf = "/usr/share/harbour-sfmail/gpg/bin/gpgconf";

// Shut down the gpg-agent serving the given homedir. GnuPG's daemons are
// designed to outlive their clients — but a surviving daemon keeps the app's
// launch sandbox alive after the UI is gone, and the launcher, still waiting
// on that sandbox, then holds its single-instance lock: every further start
// from the app grid is silently swallowed. Called on exit (same sandbox, so
// the daemon's socket is reachable) and defensively at startup (clears
// leftovers of a crashed instance where the socket is shared). Daemons respawn
// on demand, and with the zero-TTL agent cache there is nothing worth keeping
// alive between runs anyway.
//
// NOT via `gpgconf --kill`: that delegates to gpg-connect-agent, which the
// bundle prunes — and gpgconf looks for it under its compiled-in prefix, which
// does not exist on the device either. It returns 0 and does nothing. So we
// speak Assuan to the agent socket ourselves: greeting, KILLAGENT, done. The
// agent takes its scdaemon down with it. gpgconf is still the authority on
// WHERE the socket lives (runtime dir vs. homedir fallback).
// Where the agent for this homedir listens. Pure path arithmetic inside
// gpgconf, so the answer is stable for the life of the process — asked once.
static QString agentSocketPath(const QString &home)
{
    QProcess p;
    p.start(QString::fromUtf8(kGpgconf),
            QStringList() << QStringLiteral("--homedir") << home
                          << QStringLiteral("--list-dirs")
                          << QStringLiteral("agent-socket"));
    if (!p.waitForFinished(3000)) { p.kill(); return QString(); }
    return QString::fromUtf8(p.readAllStandardOutput()).trimmed();
}

// Talk to the agent: read its greeting ("OK Pleased to meet you, process N"),
// optionally tell it to quit. Returns the agent's pid, 0 if none is listening.
static int agentTalk(const QString &sock, bool kill, const QString &home)
{
    if (sock.isEmpty() || !QFileInfo::exists(sock))
        return 0;                                // no agent running: nothing to do
    QLocalSocket s;
    s.connectToServer(sock);
    if (!s.waitForConnected(1000))
        return 0;                                // stale socket file, agent already gone
    QByteArray greeting;
    if (s.waitForReadyRead(1000))
        greeting = s.readAll();
    int pid = 0;
    const int at = greeting.indexOf("process ");
    if (at >= 0) pid = greeting.mid(at + 8).trimmed().toInt();
    if (kill) {
        s.write("KILLAGENT\n");
        s.flush();
        QByteArray reply;
        if (s.waitForReadyRead(2000))
            reply = s.readAll().trimmed();       // "OK closing connection"
        qWarning() << "[gpg] agent shutdown for" << home << "->" << reply;
    }
    s.disconnectFromServer();
    return pid;
}

// The agents are started by the app itself, as its own child processes, and
// the kernel sends each one SIGTERM the moment the app's process ends —
// however it ends: a normal quit, a crash, or the system killing a hung app.
// None of the app's own shutdown code has to run for that, and none of it
// could run in the last two cases; an agent that survived there kept the
// launch sandbox alive and the app could not be started again.
//
// That only works while the agent stays our child. "--daemon" always forks
// and lets the parent exit ("--no-detach" merely skips setsid()), and a forked
// child loses the parent-death signal. So the agent runs in its supervised
// mode instead: it does not fork, and it serves a listening socket handed to
// it as file descriptor 3 — the socket is created here, at the very path gpg
// and gpgsm look for. In that mode the agent leaves the socket file behind
// when it ends; it is removed on quit, and a stale one before the next bind.
// (If gpg should get there first, it starts an agent of its own as before,
// and the shutdown over the socket still covers that one.)
class OwnAgentProcess : public QProcess
{
public:
    OwnAgentProcess(int listenFd, QObject *parent) : QProcess(parent), m_fd(listenFd) {}
protected:
    void setupChildProcess() override
    {
        // Runs in the child between fork and exec; only plain system calls.
        ::prctl(PR_SET_PDEATHSIG, SIGTERM);
        if (::getppid() == 1) ::_exit(0);        // the app is already gone
        if (m_fd != 3) ::dup2(m_fd, 3);           // dup2 clears close-on-exec
        else ::fcntl(3, F_SETFD, 0);
    }
private:
    int m_fd;
};

// A listening socket at `path`, or -1. The directories on the way are made
// private; a leftover socket file of an agent that is gone is replaced.
static int listenAt(const QString &path)
{
    const QFileInfo fi(path);
    const QString dir = fi.absolutePath();
    if (!QDir(dir).exists()) {
        QDir().mkpath(dir);
        QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    const QByteArray p = QFile::encodeName(path);
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (p.size() >= int(sizeof(addr.sun_path))) return -1;
    memcpy(addr.sun_path, p.constData(), size_t(p.size()));
    ::unlink(p.constData());
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;
    if (::bind(fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) != 0
        || ::listen(fd, 64) != 0) {
        ::close(fd);
        return -1;
    }
    ::chmod(p.constData(), 0600);
    return fd;
}

// Start the agent for one homedir on its socket. Returns the process, or
// nullptr if it did not come up (gpg then starts one itself, as before).
static QProcess *startOwnAgent(const QString &home, const QString &sock, QObject *parent)
{
    if (sock.isEmpty()) return nullptr;
    const int fd = listenAt(sock);
    if (fd < 0) {
        qWarning() << "[gpg] no agent socket for" << home << "at" << sock;
        return nullptr;
    }
    OwnAgentProcess *p = new OwnAgentProcess(fd, parent);
    p->setStandardOutputFile(QProcess::nullDevice());
    p->setStandardErrorFile(QProcess::nullDevice());
    p->start(QString::fromUtf8(kAgent),
             QStringList() << QStringLiteral("--homedir") << home
                           << QStringLiteral("--deprecated-supervised"));
    const bool started = p->waitForStarted(3000);
    ::close(fd);                        // the agent holds its own copy now
    if (started) {
        for (int i = 0; i < 40; ++i) {                   // up to 2 s
            if (agentTalk(sock, false, QString()) > 0) {
                qWarning() << "[gpg] agent started for" << home << "pid" << p->processId();
                return p;
            }
            if (p->waitForFinished(50)) break;
        }
    }
    qWarning() << "[gpg] agent for" << home << "did not come up, exit" << p->exitCode();
    if (p->state() != QProcess::NotRunning) { p->kill(); p->waitForFinished(1000); }
    delete p;
    QFile::remove(sock);
    return nullptr;
}

// Write a file only when its content differs. These are OUR managed settings,
// but the directory is a normal GnuPG home a user can also work in over ssh —
// rewriting on every start would silently drop anything they added there, and
// touching the file needlessly wakes the agent's config watch.
static void writeIfChanged(const QString &path, const QByteArray &content)
{
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray have = f.readAll();
        f.close();
        if (have == content) return;
    }
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(content);
        f.close();
    }
}

// Where decrypted content is put down so the UI can show or hand it on. Both
// are caches, not storage: whatever is in them is plaintext of somebody's mail.
static QString decryptedCacheDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/decrypted");
}
static QString stagingDir()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dir.isEmpty()) dir = QDir::homePath() + QStringLiteral("/Downloads");
    return dir + QStringLiteral("/sfmail");
}

// Create the staging directory and tell the media indexer to stay out of it.
// The indexer walks the whole download folder, so without this marker every
// decrypted image the user opened turned up in the picture gallery — a
// plaintext copy of encrypted mail, listed next to the holiday photos. The
// device's indexer skips any directory containing one of these files (its own
// "ignored directories with content" setting names them); both are written
// because that list is configuration, not a promise.
static void ensureStagingDir()
{
    const QString dir = stagingDir();
    QDir().mkpath(dir);
    static const char *markers[] = { ".trackerignore", ".nomedia" };
    for (unsigned i = 0; i < sizeof(markers) / sizeof(markers[0]); ++i) {
        const QString m = dir + QLatin1Char('/') + QLatin1String(markers[i]);
        if (QFileInfo::exists(m)) continue;
        QFile f(m);
        if (f.open(QIODevice::WriteOnly)) f.close();
    }
}

// Empty the plaintext caches. Called at startup and when the app quits, so a
// decrypted attachment lives exactly as long as the session that opened it.
// The staging copy under Downloads matters most: that directory is readable by
// every app holding the Downloads permission, and nothing else ever cleans it.
void GpgEngine::purgePlaintextCaches()
{
    int n = 0;
    const QStringList dirs = QStringList() << decryptedCacheDir()
                                           << (QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                                               + QStringLiteral("/smime-decrypted"))
                                           << stagingDir();
    for (const QString &d : dirs) {
        QDir dd(d);
        if (!dd.exists()) continue;
        for (const QString &f : dd.entryList(QDir::Files | QDir::Hidden)) {
            if (QFile::remove(dd.filePath(f))) ++n;
        }
    }
    // The purge takes the indexer markers with it (they are files like any
    // other); put them back before the next attachment is staged.
    ensureStagingDir();
    if (n) qWarning() << "[gpg] cleared" << n << "plaintext cache file(s)";
}

// Per-app keyring (modern format), separate from the unusable system ~/.gnupg.
static QString keyringHome()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/gnupg");
}

QString GpgEngine::gnupgHome() const { return keyringHome(); }

QString GpgEngine::appVersion() const { return QStringLiteral(SFMAIL_VERSION); }

GpgEngine::GpgEngine(QObject *parent) : QObject(parent)
{
    s_instance = this;
    const QString home = keyringHome();
    QDir().mkpath(home);
    QFile::setPermissions(home, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    // Harden gpg-agent: never keep an unlocked secret key in agent memory beyond a
    // single operation. With cache TTL 0 + ignore-cache-for-signing the key is
    // decrypted only for the moment it is used, then dropped — shrinking the window
    // in which a live attacker (code execution on the unlocked device) could scrape
    // it from RAM. We always pass the passphrase via loopback anyway, so no UX cost.
    writeIfChanged(home + QStringLiteral("/gpg-agent.conf"),
                   "default-cache-ttl 0\n"
                   "max-cache-ttl 0\n"
                   "ignore-cache-for-signing\n"
                   "allow-loopback-pinentry\n"
                   "disable-scdaemon\n");

    // gpg.conf: the bundled gpg's RPATH points at the old -pgp prefix, and its
    // compiled-in agent path likewise — pin the agent to OUR bundled binary.
    // (Previously passed per-invocation as --agent-program; with GPGME the gpg
    // command line is not ours to build, so the config file carries it.)
    writeIfChanged(home + QStringLiteral("/gpg.conf"),
                   QByteArray("agent-program ") + kAgent + "\n");

    // Environment for GPGME and the gpg/gpg-agent processes it spawns: the
    // bundled binaries' RPATH points at the absent -pgp prefix, so they need
    // LD_LIBRARY_PATH (children read the environment fresh at exec time); PATH
    // lets GPGME find the bundled gpgconf for engine discovery. Set BEFORE any
    // GPGME call. (In-process resolution of libgpgme itself goes through this
    // plugin's DT_RPATH — LD_LIBRARY_PATH cannot affect an already-running
    // loader.)
    const QByteArray oldLlp = qgetenv("LD_LIBRARY_PATH");
    qputenv("LD_LIBRARY_PATH", oldLlp.isEmpty() ? QByteArray(kLibDir)
                                                : QByteArray(kLibDir) + ":" + oldLlp);
    qputenv("PATH", QByteArray(kStackBin) + ":" + qgetenv("PATH"));
    qputenv("GNUPGHOME", home.toUtf8());

    // Both keyring homes spawn agents; neither may outlive the app (see
    // agentTalk above). Clean up leftovers now, and again when the
    // app quits.
    const QString smimeHome =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/smime");
    // The S/MIME engine prepares its home only when first used — later than
    // the agents start. An agent started without its gpg-agent.conf would run
    // the whole session without loopback pinentry, so the home is prepared
    // here as well, with the very same file.
    QDir().mkpath(smimeHome);
    QFile::setPermissions(smimeHome, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    writeIfChanged(smimeHome + QStringLiteral("/gpg-agent.conf"), QByteArray(kSmimeAgentConf));
    m_agentSockets << agentSocketPath(home) << agentSocketPath(smimeHome);
    m_agentHomes   << home << smimeHome;
    for (int i = 0; i < m_agentSockets.size(); ++i) {
        if (agentTalk(m_agentSockets.at(i), true, m_agentHomes.at(i)) <= 0) continue;
        // Give the old agent a moment to let go of its socket.
        for (int w = 0; w < 20 && agentTalk(m_agentSockets.at(i), false, QString()) > 0; ++w)
            QThread::msleep(50);
    }
    // Then this session's agents, tied to this process (see OwnAgentProcess).
    QVariantList agentPids;
    for (int i = 0; i < m_agentSockets.size(); ++i) {
        QProcess *p = startOwnAgent(m_agentHomes.at(i), m_agentSockets.at(i), this);
        m_agentProcs << p;
        agentPids << (p ? int(p->processId()) : 0);
    }
    publishAgentPids(agentPids);
    // Plaintext left over from a previous run (a crash, a kill) goes now, and
    // whatever this session decrypts goes when it ends.
    purgePlaintextCaches();
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this,
            [this]() {
        // Plaintext first: should the rest of the shutdown be cut short, the
        // decrypted copies are gone already.
        purgePlaintextCaches();
        for (int i = 0; i < m_agentSockets.size(); ++i) {
            if (agentTalk(m_agentSockets.at(i), true, m_agentHomes.value(i)) <= 0)
                qWarning() << "[gpg] no agent listening for" << m_agentHomes.value(i);
            // A supervised agent leaves its socket file behind.
            if (QProcess *p = m_agentProcs.value(i)) {
                if (!p->waitForFinished(1000)) p->kill();
                QFile::remove(m_agentSockets.at(i));
            }
        }
        // Gone now: the crash handler must not signal these pids any more.
        publishAgentPids(QVariantList());
    });
    // A crash never reaches aboutToQuit, and a surviving agent then blocks the
    // next start from the icon. Keep the current agent pids where the signal
    // handler can reach them (property "sfmailAgentPids", read by main.cpp).
    QTimer *agentWatch = new QTimer(this);
    agentWatch->setInterval(15000);
    connect(agentWatch, &QTimer::timeout, this, [this]() {
        // Our own agents are known; only where gpg had to start one itself is
        // the socket asked (a blocking round trip, so not more than needed).
        QVariantList pids;
        for (int i = 0; i < m_agentSockets.size(); ++i) {
            QProcess *p = m_agentProcs.value(i);
            if (p && p->state() == QProcess::Running) pids << int(p->processId());
            else pids << agentTalk(m_agentSockets.at(i), false, QString());
        }
        publishAgentPids(pids);
    });
    agentWatch->start();

    // Pin the OpenPGP engine to OUR bundled gpg + keyring home, GLOBALLY, before
    // any context is created. Without this, checkEngine() and every fresh
    // context/job fall back to libgpgme's compiled-in default gpg path (the
    // absent -pgp prefix) → decrypt fails then crashes. GpgME++ 1.18 has no
    // global setter, so this one raw-C call remains (see the <gpgme.h> note).
    GpgME::initializeLibrary();
    GpgME::setDefaultLocale(LC_CTYPE, setlocale(LC_CTYPE, nullptr));
    const QByteArray homeUtf8 = home.toUtf8();
    gpgme_set_engine_info(GPGME_PROTOCOL_OpenPGP, kGpg, homeUtf8.constData());
    // Same pin for the CMS branch — the counterpart was forgotten when OpenPGP
    // got fixed (0.5.0): without it gpgme keeps the compiled-in -pgp prefix for
    // gpgsm (absent on the device) and every touch of GPGME_PROTOCOL_CMS logs
    // "gpgsm version 1.0.0 installed, but at least version 2.0.4 required".
    // SmimeEngine itself is unaffected (runs gpgsm via QProcess) — this fixes
    // gpgme's view. Homedir = the S/MIME keystore, NOT the gnupg dir.
    const QByteArray smimeHomeUtf8 = smimeHome.toUtf8();
    gpgme_set_engine_info(GPGME_PROTOCOL_CMS, kGpgsm, smimeHomeUtf8.constData());
    m_available = QFileInfo::exists(QString::fromUtf8(kGpg))
                  && !GpgME::checkEngine(GpgME::OpenPGP);
    qWarning() << "[gpg] gpgme++" << GPGMEPP_VERSION_STRING << "engine" << kGpg
               << "available=" << m_available;

    // --- DIAGNOSTIC (0.3.80 + 0.3.87): trace the send lifecycle at the QMF store
    // level — INDEPENDENT of which send path ran (plain mail goes through Nemo.Email,
    // not our engine, so logging in our send code would miss it). A user reports that
    // after sending on a POP3 account the message shows up in several folders at once
    // (drafts/sent/trash/outbox). These listeners show where a sent message lands and
    // whether it moves (outbox→sent) or stays stuck. All loads are metadata-only
    // (QMailMessageMetaData), never a full QMailMessage(id) which would freeze the GUI
    // (see memory qmailmessage-im-plugin-friert-app-ein). Filtered to OUTGOING mail so
    // an inbox sync does not flood the log. Toggle via About → Diagnostics.
    // These listeners load metadata for EVERY message the store reports, which on
    // a first sync of a large mailbox is thousands of loads on the GUI thread —
    // exactly while the retrieval queue is busiest. They exist for diagnosis, so
    // they are wired up only when the on-device log is switched on.
    // Messages can leave the store without anyone here having asked. A folder
    // sync hands the server the last word over the local copies: a folder the
    // server reports as empty is emptied on the device too — permanently, with
    // no removal record and with the stored message files. Those copies can be
    // the only ones left, so this is not something to swallow in silence. What
    // the app deletes itself is announced beforehand (noteOwnDelete), so what
    // reaches the user here came from the server side.
    if (QMailStore *st = QMailStore::instance()) {
        // What sits in an outbox leaves it once it is sent — for IMAP accounts
        // as a removal, the copy in the sent folder being a new message. Those
        // ids are known beforehand, so they are not taken for vanished mail.
        connect(&m_retryTimer, &QTimer::timeout, this, [this]() { retryOutboxesAutomatically(); });
        m_outboxSeenRefresh.setSingleShot(true);
        m_outboxSeenRefresh.setInterval(300);
        connect(&m_outboxSeenRefresh, &QTimer::timeout, this, [this]() { refreshOutboxSeen(); });
        connect(st, &QMailStore::messagesAdded, this,
                [this](const QMailMessageIdList &) { m_outboxSeenRefresh.start(); });
        connect(st, &QMailStore::messagesUpdated, this,
                [this](const QMailMessageIdList &) { m_outboxSeenRefresh.start(); });
        refreshOutboxSeen();
        connect(st, &QMailStore::messagesRemoved, this,
                [this](const QMailMessageIdList &ids) {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            for (auto it = m_ownDeletes.begin(); it != m_ownDeletes.end(); ) {
                if (now - it.value() > 30000) it = m_ownDeletes.erase(it);
                else ++it;
            }
            int unexpected = 0;
            int sent = 0;
            for (const QMailMessageId &id : ids) {
                if (m_ownDeletes.remove(id.toULongLong()) > 0) continue;
                if (m_outboxSeen.remove(id.toULongLong())) { ++sent; continue; }
                ++unexpected;
            }
            if (sent > 0) {
                qWarning() << "[send]" << sent << "message(s) left the outbox";
                emit outboxChanged();
            }
            if (unexpected <= 0) return;
            if (now < m_ownDeleteWindow) {
                qWarning() << "[sync]" << unexpected
                           << "message(s) removed while our own batch delete was running";
                return;
            }
            qWarning() << "[sync]" << unexpected
                       << "message(s) removed by the store on their own - "
                          "the server does not have them any more";
            emit messagesVanished(unexpected);
        });
    }

    QSettings diagSettings(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                           + QStringLiteral("/signed.ini"), QSettings::IniFormat);
    const bool wantDiag = diagSettings.value(QStringLiteral("debugLogging"), false).toBool();
    QMailStore *diagStore = wantDiag ? QMailStore::instance() : nullptr;
    if (QMailStore *st = diagStore) {
        const quint64 outMask = QMailMessage::Outgoing | QMailMessage::Sent
                              | QMailMessage::Outbox | QMailMessage::Draft;
        connect(st, &QMailStore::messagesRemoved, this,
                [](const QMailMessageIdList &ids) {
            QStringList s;
            for (const QMailMessageId &id : ids) s << QString::number(id.toULongLong());
            qWarning() << "[diag] msgRemoved n=" << ids.size() << "ids=" << s.join(QStringLiteral(","));
        });
        connect(st, &QMailStore::messagesAdded, this,
                [outMask](const QMailMessageIdList &ids) {
            for (const QMailMessageId &id : ids) {
                QMailMessageMetaData m(id);
                if (!(m.status() & outMask)) continue;   // skip incoming (avoid flood)
                qWarning() << "[diag] msgAdded id=" << id.toULongLong()
                           << "folder=" << m.parentFolderId().toULongLong()
                           << "acct=" << m.parentAccountId().toULongLong()
                           << "status=0x" + QString::number(m.status(), 16);
            }
        });
        // Folder/status changes: trace a message moving (outbox→sent) or staying put.
        // Filter to in-flight mail (Outgoing/Outbox/Draft) — NOT plain Sent, which
        // would re-log every sent message on each sync. Use messagesUpdated (ID list)
        // rather than messageDataUpdated: same simple signature as Added/Removed, and
        // it connects cleanly on Qt 5.6.
        const quint64 moveMask = QMailMessage::Outgoing | QMailMessage::Outbox | QMailMessage::Draft;
        connect(st, &QMailStore::messagesUpdated, this,
                [moveMask](const QMailMessageIdList &ids) {
            for (const QMailMessageId &id : ids) {
                QMailMessageMetaData m(id);
                if (!(m.status() & moveMask)) continue;
                qWarning() << "[diag] msgUpdated id=" << id.toULongLong()
                           << "folder=" << m.parentFolderId().toULongLong()
                           << "status=0x" + QString::number(m.status(), 16);
            }
        });
    }
}

// ---------------------------------------------------------------------------
// GpgME++/QGpgME plumbing. Data stays in memory (GpgME::Data) — no plaintext
// temp files; the passphrase reaches gpg-agent through the loopback
// PassphraseProvider — no hand-built stdin piping; results and errors are
// typed — no stderr parsing.

// A MIME boundary must merely be unique and must not occur in the body. Ours used
// to be built from the app's name plus the payload size ("sfmail2479x8"), which is
// both deterministic — two mails of equal size to equally many recipients got the
// SAME boundary — and a fingerprint that identifies this client in every message
// it ever sent. Random and neutral is what every other client does.
static QByteArray mimeBoundary()
{
    return "=_" + QUuid::createUuid().toRfc4122().toHex();
}

// ---------------------------------------------------------------------------

// Passphrase for one operation, handed to GPGME's loopback machinery through
// the GpgME++ PassphraseProvider interface. The provider just hands over what
// it was given (a retry after a wrong one → cancel instead of looping forever).
// Given nothing, it cancels and remembers that it was asked: a key without a
// passphrase never asks, so a decrypt can be tried first and the dialog shown
// only when the key really needs one. The agent caches no passphrase
// (cache-ttl 0), so "was asked" always means "this key is protected".
class OnePassphraseProvider : public GpgME::PassphraseProvider
{
public:
    explicit OnePassphraseProvider(const QString &pass) : m_pass(pass.toUtf8()) {}
    // m_pass is our own sole-owner copy — zero it before the memory is freed.
    ~OnePassphraseProvider() override { m_pass.fill('\0'); }
    char *getPassphrase(const char * /*uidHint*/, const char * /*description*/,
                        bool previousWasBad, bool &canceled) override
    {
        if (m_pass.isEmpty()) { m_asked = true; canceled = true; return nullptr; }
        if (previousWasBad) { canceled = true; return nullptr; }
        return strdup(m_pass.constData());   // wiped + freed by GpgME++
    }
    // Tried without a passphrase and the key wanted one.
    bool needsPassphrase() const { return m_asked; }
private:
    QByteArray m_pass;
    bool m_asked = false;
};

// Context configured for the bundled engine and our keyring; armored output;
// loopback pinentry when a passphrase provider is given.
static std::unique_ptr<GpgME::Context> makeCtx(GpgME::PassphraseProvider *pp = nullptr,
                                               bool armor = true)
{
    std::unique_ptr<GpgME::Context> ctx = GpgME::Context::create(GpgME::OpenPGP);
    if (!ctx) return ctx;
    ctx->setEngineFileName(kGpg);
    ctx->setEngineHomeDirectory(keyringHome().toUtf8().constData());
    if (armor) ctx->setArmor(true);
    if (pp) {
        ctx->setPinentryMode(GpgME::Context::PinentryLoopback);
        ctx->setPassphraseProvider(pp);
    }
    return ctx;
}

// Point a QGpgME job's context at the bundled engine/keyring (+ optional
// loopback passphrase provider). Must run BEFORE the job executes.
static void configureJob(QGpgME::Job *job, GpgME::PassphraseProvider *pp = nullptr)
{
    GpgME::Context *ctx = QGpgME::Job::context(job);
    if (!ctx) return;
    ctx->setEngineFileName(kGpg);
    ctx->setEngineHomeDirectory(keyringHome().toUtf8().constData());
    if (pp) {
        ctx->setPinentryMode(GpgME::Context::PinentryLoopback);
        ctx->setPassphraseProvider(pp);
    }
}

// Whole content of a GpgME data buffer (from the start).
static QByteArray dataToBytes(GpgME::Data &data)
{
    const std::string s = data.toString();
    return QByteArray(s.data(), static_cast<int>(s.size()));
}

static QString gpgErrString(const GpgME::Error &err)
{
    return QString::fromUtf8(err.asString());
}

// Human-friendly message for the common failures (locale-independent — mapped
// from the typed error code, not from gpg's stderr text).
// Is there any secret key at all in this keyring? Used to tell "the message is
// not for you" apart from "you have no key yet" — the same GnuPG error code
// covers both, and telling a new user they are not a recipient when they simply
// have not set up a key sends them looking in the wrong place.
static bool haveAnySecretKey()
{
    QGpgME::Protocol *pg = QGpgME::openpgp();
    std::unique_ptr<QGpgME::KeyListJob> job(pg ? pg->keyListJob(false) : nullptr);
    if (!job) return true;                 // cannot tell: keep the neutral wording
    std::vector<GpgME::Key> keys;
    job->exec(QStringList(), true, keys);
    return !keys.empty();
}

static QString friendlyGpgError(const GpgME::Error &err)
{
    switch (err.code()) {
    case GPG_ERR_NO_SECKEY:
        return haveAnySecretKey()
            ? QStringLiteral("This message is not encrypted to your key — you are not one of its recipients.")
            : QStringLiteral("There is no private key in this app yet. Import your key, or create one "
                             "under Keys, before you can read encrypted mail.");
    case GPG_ERR_BAD_PASSPHRASE:
    case GPG_ERR_CANCELED:   // loopback provider cancels on a retry after a bad passphrase
        return QStringLiteral("Wrong passphrase.");
    case GPG_ERR_NO_DATA:
        return QStringLiteral("No PGP data found in this part.");
    default:
        return gpgErrString(err);
    }
}

// ISO date for a key/subkey timestamp (0/negative → "").
static QString keyEpochDate(long t)
{
    if (t <= 0) return QString();
    return QDateTime::fromTime_t(static_cast<uint>(t)).date().toString(Qt::ISODate);
}

// Parse a gpg expire spec ("2y", "18m"?, "0", "never", "2027-12-31") into
// seconds-from-now for Context::setExpire()/createKeyEx(). 0 = never expires.
static unsigned long expirySpecToSeconds(const QString &spec)
{
    const QString s = spec.trimmed().toLower();
    if (s.isEmpty() || s == QLatin1String("0") || s == QLatin1String("never"))
        return 0;
    QRegExp re(QStringLiteral("^(\\d+)([ymwd]?)$"));
    if (re.exactMatch(s)) {
        const qint64 n = re.cap(1).toLongLong();
        const QString u = re.cap(2);
        qint64 days = n;                       // gpg treats a bare number as days
        if (u == QLatin1String("y")) days = n * 365;
        else if (u == QLatin1String("m")) days = n * 30;
        else if (u == QLatin1String("w")) days = n * 7;
        return static_cast<unsigned long>(days * 86400);
    }
    const QDateTime dt = QDateTime::fromString(s, Qt::ISODate);
    if (dt.isValid()) {
        const qint64 secs = QDateTime::currentDateTime().secsTo(dt);
        return secs > 0 ? static_cast<unsigned long>(secs) : 0;
    }
    return 0;
}

// Identity of the key with this fingerprint/keyid as it is stored HERE: primary
// user id plus every address on the key. Empty map if the key is not in the ring.
static QVariantMap lookupKeyIdentity(const QString &fprOrId)
{
    QVariantMap m;
    if (fprOrId.isEmpty()) return m;
    std::unique_ptr<GpgME::Context> ctx = makeCtx();
    if (!ctx) return m;
    GpgME::Error kerr;
    const GpgME::Key key = ctx->key(fprOrId.toUtf8().constData(), kerr, false);
    if (kerr || key.isNull()) return m;
    const char *uid = key.userID(0).id();
    m[QStringLiteral("uid")] = uid ? QString::fromUtf8(uid) : QString();
    QStringList emails;
    for (const GpgME::UserID &u : key.userIDs()) {
        if (u.isRevoked() || u.isInvalid()) continue;
        const QString e = QString::fromUtf8(u.email() ? u.email() : "").toLower();
        if (!e.isEmpty() && !emails.contains(e)) emails << e;
    }
    m[QStringLiteral("emails")] = emails;
    return m;
}

static QString validityName(GpgME::Signature::Validity v)
{
    switch (v) {
    case GpgME::Signature::Ultimate: return QStringLiteral("ultimate");
    case GpgME::Signature::Full:     return QStringLiteral("full");
    case GpgME::Signature::Marginal: return QStringLiteral("marginal");
    case GpgME::Signature::Never:    return QStringLiteral("never");
    case GpgME::Signature::Undefined:return QStringLiteral("undefined");
    default:                         return QStringLiteral("unknown");
    }
}

// Everything the reader needs to judge a signature, as data rather than prose.
// GpgME reports the verdict twice: as an error code and as summary bits. A
// revoked or expired signing key still yields a mathematically GOOD signature,
// so those bits must be read — deciding on the error code alone (what this used
// to do) showed a revoked key as an ordinary signed message.
//   status: "" none | good | bad | nokey | revoked | key-expired | sig-expired | error
static QVariantMap signatureInfo(const GpgME::VerificationResult &vr)
{
    QVariantMap m;
    m[QStringLiteral("status")] = QString();
    if (vr.numSignatures() == 0) return m;

    const GpgME::Signature s = vr.signature(0);
    const unsigned int sum = static_cast<unsigned int>(s.summary());
    const int code = s.status().code();
    const QString fpr = QString::fromUtf8(s.fingerprint() ? s.fingerprint() : "").toUpper();

    QString status;
    if (code == GPG_ERR_BAD_SIGNATURE || (sum & GpgME::Signature::Red))
        status = QStringLiteral("bad");
    else if (code == GPG_ERR_NO_PUBKEY || (sum & GpgME::Signature::KeyMissing))
        status = QStringLiteral("nokey");
    else if (code == GPG_ERR_CERT_REVOKED || (sum & GpgME::Signature::KeyRevoked))
        status = QStringLiteral("revoked");
    else if (code == GPG_ERR_KEY_EXPIRED || (sum & GpgME::Signature::KeyExpired))
        status = QStringLiteral("key-expired");
    else if (code == GPG_ERR_SIG_EXPIRED || (sum & GpgME::Signature::SigExpired))
        status = QStringLiteral("sig-expired");
    else if (code == GPG_ERR_NO_ERROR)
        status = QStringLiteral("good");
    else
        status = QStringLiteral("error");

    const QVariantMap ident = lookupKeyIdentity(fpr);
    m[QStringLiteral("status")]   = status;
    m[QStringLiteral("fpr")]      = fpr;
    m[QStringLiteral("keyId")]    = fpr.right(16);
    m[QStringLiteral("uid")]      = ident.value(QStringLiteral("uid"));
    m[QStringLiteral("emails")]   = ident.value(QStringLiteral("emails"), QStringList());
    m[QStringLiteral("validity")] = validityName(s.validity());
    m[QStringLiteral("count")]    = int(vr.numSignatures());
    m[QStringLiteral("error")]    = s.status().asString() ? QString::fromUtf8(s.status().asString()) : QString();
    return m;
}

// One-line rendering of the map above, for the places that show plain text
// (the raw-info page, the signed-memory store). The reader page builds its own
// wording from the status so it can colour it — this is the fallback.
static QString signatureNote(const QVariantMap &sig)
{
    const QString st = sig.value(QStringLiteral("status")).toString();
    if (st.isEmpty()) return QString();
    const QStringList emails = sig.value(QStringLiteral("emails")).toStringList();
    const QString who = !emails.isEmpty() ? emails.first()
                      : sig.value(QStringLiteral("uid")).toString().isEmpty()
                        ? sig.value(QStringLiteral("keyId")).toString()
                        : sig.value(QStringLiteral("uid")).toString();
    if (st == QLatin1String("good"))        return QStringLiteral("Good signature from \"%1\"").arg(who);
    if (st == QLatin1String("bad"))         return QStringLiteral("⚠ BAD signature — do not trust this message!");
    if (st == QLatin1String("nokey"))       return QStringLiteral("Signed, but the signer's public key is missing — cannot verify.");
    if (st == QLatin1String("revoked"))     return QStringLiteral("⚠ Signed with a REVOKED key (%1).").arg(who);
    if (st == QLatin1String("key-expired")) return QStringLiteral("Signed with an expired key (%1).").arg(who);
    if (st == QLatin1String("sig-expired")) return QStringLiteral("The signature itself has expired (%1).").arg(who);
    return QStringLiteral("Signature could not be checked.");
}

QVariantList GpgEngine::listKeys(bool secret, const QString &pattern)
{
    QVariantList result;
    // QGpgME::openpgp() returns nullptr if the OpenPGP engine check fails —
    // dereferencing it to build a job would SIGSEGV before the !job guard. Take
    // the backend into a local and let the guard catch a null backend too.
    QGpgME::Protocol *pg = QGpgME::openpgp();
    std::unique_ptr<QGpgME::KeyListJob> job(pg ? pg->keyListJob(false) : nullptr);
    if (!job) return result;
    configureJob(job.get());
    // WithSecret flags Key::hasSecret already on the public listing, so hasSecret
    // needs no second pass over the secret keyring.
    if (GpgME::Context *ctx = QGpgME::Job::context(job.get()))
        ctx->setKeyListMode(GpgME::Local | GpgME::WithSecret);

    // An address pattern goes to GnuPG in ANGLE BRACKETS. Bare text is matched
    // as a SUBSTRING (userids.c, KEYDB_SEARCH_MODE_SUBSTR), so a lookup for
    // "bob@example.com" would also find a key for "bob@example.com.attacker" —
    // and a recipient search must never resolve to somebody else's key. The
    // bracket form is GnuPG's exact-address mode.
    QStringList pat;
    if (!pattern.isEmpty()) {
        const QString p = pattern.trimmed();
        const bool isAddress = p.contains(QLatin1Char('@')) && !p.startsWith(QLatin1Char('<'))
                               && !p.startsWith(QLatin1String("0x"));
        pat << (isAddress ? (QLatin1Char('<') + p + QLatin1Char('>')) : p);
    }
    std::vector<GpgME::Key> keys;
    job->exec(pat, secret, keys);
    for (const GpgME::Key &key : keys) {
        const GpgME::Subkey pk = key.subkey(0);   // primary key
        if (pk.isNull()) continue;
        QVariantMap m;
        m["keyId"] = QString::fromUtf8(pk.keyID() ? pk.keyID() : "");
        m["fingerprint"] = QString::fromUtf8(pk.fingerprint() ? pk.fingerprint() : "");
        m["expired"] = key.isExpired();
        m["revoked"] = key.isRevoked();
        m["bits"] = QString::number(pk.length());
        m["algo"] = QString::fromUtf8(pk.publicKeyAlgorithmAsString());
        m["created"] = keyEpochDate(pk.creationTime());
        m["expires"] = pk.neverExpires() ? QStringLiteral("never")
                                         : keyEpochDate(pk.expirationTime());
        const GpgME::UserID u = key.userID(0);
        if (!u.isNull()) {
            m["uid"] = QString::fromUtf8(u.id() ? u.id() : "");
            m["name"] = QString::fromUtf8(u.name() ? u.name() : "");
            m["email"] = QString::fromUtf8(u.email() ? u.email() : "");
        }
        QStringList emails;
        for (const GpgME::UserID &uu : key.userIDs()) {
            if (uu.isRevoked() || uu.isInvalid()) continue;
            const QString e = QString::fromUtf8(uu.email() ? uu.email() : "").toLower();
            if (!e.isEmpty() && !emails.contains(e)) emails << e;
        }
        m["emails"] = emails;
        m["hasSecret"] = secret ? true : key.hasSecret();
        // Whether the key can encrypt at all (a signing-only key must fall out
        // of recipient selection up front, not fail later inside the encrypt job).
        m["canEncrypt"] = key.canEncrypt();
        result.append(m);
    }
    return result;
}

QVariantList GpgEngine::publicKeys(const QString &pattern) { return listKeys(false, pattern); }
QVariantList GpgEngine::secretKeys(const QString &pattern) { return listKeys(true, pattern); }

QString GpgEngine::exportPublicKey(const QString &fingerprint)
{
    std::unique_ptr<GpgME::Context> ctx = makeCtx();
    if (!ctx) return QString();
    GpgME::Data out;
    QString result;
    if (!ctx->exportPublicKeys(fingerprint.toUtf8().constData(), out))
        result = QString::fromUtf8(dataToBytes(out));
    return result;
}

QString GpgEngine::exportSecretKey(const QString &fingerprint, const QString &passphrase)
{
    // The agent asks for the key's passphrase to re-encrypt the export; the
    // loopback provider supplies it. The exported block stays protected.
    OnePassphraseProvider pp(passphrase);
    std::unique_ptr<GpgME::Context> ctx = makeCtx(&pp);
    if (!ctx) return QString();
    GpgME::Data out;
    QString result;
    // exportPublicKeys() REJECTS ExportSecret with GPG_ERR_INV_FLAG (gpgme 1.18
    // context.cpp:635) — secret export has its own entry point. Broken since the
    // 0.5.0 GPGME port, found 2026-08-14 in the experimental tree.
    const GpgME::Error err = ctx->exportSecretKeys(fingerprint.toUtf8().constData(), out);
    if (!err) result = QString::fromUtf8(dataToBytes(out));
    else qWarning() << "[gpg] export-secret failed:" << gpgErrString(err);
    return result;
}

QString GpgEngine::saveKeyToDocuments(const QString &fingerprint, bool secret,
                                      const QString &passphrase)
{
    const QString armored = secret ? exportSecretKey(fingerprint, passphrase)
                                    : exportPublicKey(fingerprint);
    if (armored.isEmpty()) return QString();
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (dir.isEmpty()) dir = QDir::homePath() + QStringLiteral("/Documents");
    QDir().mkpath(dir);
    const QString shortId = fingerprint.right(16);
    const QString name = QStringLiteral("sfmail-") + shortId
                       + (secret ? QStringLiteral("-secret") : QString()) + QStringLiteral(".asc");
    const QString path = dir + QStringLiteral("/") + name;
    // Report the path only if every byte reached the disk. A backup that was
    // silently truncated (storage full) and reported as done is how a user
    // deletes the only copy of a key.
    QByteArray payload = armored.toUtf8();
    const bool written = writeBackupFile(path, payload);
    payload.fill(0);
    return written ? path : QString();
}

// Best-effort secure delete of a file the user picked for import (its real path,
// wherever the picker found it — Downloads, Documents, /sdcard, …). Overwrites the
// content once before unlinking; on flash storage true shredding isn't guaranteed
// (wear levelling), but it removes the plaintext path. Returns true if removed.
bool GpgEngine::shredFile(const QString &path)
{
    QString p = path;
    if (p.startsWith(QStringLiteral("file://"))) p = p.mid(7);
    QFile f(p);
    if (!f.exists()) return false;
    if (f.open(QIODevice::ReadWrite)) {
        const qint64 sz = f.size();
        QByteArray zeros(static_cast<int>(qMin<qint64>(sz, 1 << 16)), '\0');
        qint64 written = 0;
        f.seek(0);
        while (written < sz) {
            const qint64 n = f.write(zeros.constData(), qMin<qint64>(zeros.size(), sz - written));
            if (n <= 0) break;
            written += n;
        }
        f.flush();
        f.close();
    }
    return QFile::remove(p);
}

void GpgEngine::liftSizeLimit()
{
    m_sizeLimitUntil = QDateTime::currentDateTime().addSecs(15 * 60);
    emit sizeLimitChanged();
}

bool GpgEngine::sizeLimitLifted()
{
    return m_sizeLimitUntil.isValid() && QDateTime::currentDateTime() < m_sizeLimitUntil;
}

QString GpgEngine::saveAttachmentToDocuments(const QString &cachePathOrUrl,
                                             const QString &suggestedName)
{
    return saveAttachmentTo(cachePathOrUrl, suggestedName, QString());
}

QString GpgEngine::saveAttachmentTo(const QString &cachePathOrUrl,
                                    const QString &suggestedName, const QString &destFolder)
{
    QString src = cachePathOrUrl;
    if (src.startsWith(QStringLiteral("file://"))) src = src.mid(7);
    if (!QFileInfo::exists(src)) return QString();
    QString dir = destFolder;
    if (dir.startsWith(QStringLiteral("file://"))) dir = dir.mid(7);
    if (dir.isEmpty()) dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (dir.isEmpty()) dir = QDir::homePath() + QStringLiteral("/Documents");
    QDir().mkpath(dir);
    QString base = suggestedName.trimmed();
    if (base.isEmpty()) base = QFileInfo(src).fileName();
    base = base.section('/', -1).section('\\', -1);   // basename only — no traversal
    if (base.isEmpty()) base = QStringLiteral("attachment");
    QString target = dir + QStringLiteral("/") + base;
    if (QFileInfo::exists(target)) {                  // de-duplicate
        QString stem = base, ext;
        const int dot = base.lastIndexOf('.');
        if (dot > 0) { stem = base.left(dot); ext = base.mid(dot); }
        for (int i = 1; i < 1000; ++i) {
            target = dir + QStringLiteral("/") + stem + QStringLiteral("-%1").arg(i) + ext;
            if (!QFileInfo::exists(target)) break;
        }
    }
    if (!QFile::copy(src, target)) return QString();
    return target;
}

QString GpgEngine::stageForOpen(const QString &cachePathOrUrl,
                                const QString &suggestedName)
{
    QString src = cachePathOrUrl;
    if (src.startsWith(QStringLiteral("file://"))) src = src.mid(7);
    if (!QFileInfo::exists(src)) return QString();

    // ~/Downloads/sfmail — Downloads is whitelisted for other apps by Sailjail,
    // and the directory is marked so the media indexer skips it.
    const QString dir = stagingDir();
    ensureStagingDir();

    QString base = suggestedName.trimmed();
    if (base.isEmpty()) base = QFileInfo(src).fileName();
    base = base.section('/', -1).section('\\', -1);   // basename only — no traversal
    if (base.isEmpty()) base = QStringLiteral("attachment");

    const QString target = dir + QStringLiteral("/") + base;
    if (QFileInfo::exists(target)) QFile::remove(target);   // refresh, don't duplicate
    if (!QFile::copy(src, target)) return QString();
    // This copy leaves our sandbox so another app can open it; it is removed
    // again when this session ends (see purgePlaintextCaches).
    // The private decrypted cache is owner-only (0600); make the staged copy
    // readable so the target app (a separate sandboxed process) can open it.
    QFile::setPermissions(target, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                | QFileDevice::ReadGroup | QFileDevice::ReadOther);

    // Asking the mail framework for an attachment makes it drop a copy in the
    // user's download folder — a location the media indexer walks, so every
    // image the user merely LOOKED at ended up in the picture gallery and
    // stayed there. Now that the file has been staged where the indexer does
    // not go, that copy has done its job and is removed. Keeping an attachment
    // is what "Save as…" is for, and it remains untouched. Only the download
    // folder itself is cleaned up this way: our own plaintext cache is left
    // alone (it is wiped wholesale when the app starts and quits), and the
    // staged copy obviously must survive its own staging.
    const QString real = QFileInfo(src).canonicalFilePath();
    if (!real.isEmpty() && real != QFileInfo(target).canonicalFilePath()) {
        QString down = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        if (down.isEmpty()) down = QDir::homePath() + QStringLiteral("/Downloads");
        const QString downReal = QDir(down).canonicalPath();
        const QString stageReal = QDir(dir).canonicalPath();
        const bool inDownloads = !downReal.isEmpty()
                && real.startsWith(downReal + QLatin1Char('/'));
        const bool inStaging = !stageReal.isEmpty()
                && real.startsWith(stageReal + QLatin1Char('/'));
        if (inDownloads && !inStaging)
            QFile::remove(real);
    }
    return target;
}

bool GpgEngine::fileExists(const QString &pathOrUrl) const
{
    QString p = pathOrUrl;
    if (p.startsWith(QStringLiteral("file://"))) p = p.mid(7);
    return !p.isEmpty() && QFileInfo::exists(p);
}

// Where the store keeps this message's raw RFC 2822 file (defined further down,
// next to the other store helpers).
static QString messageFilePath(int messageId);
static QString unfoldHeaders(const QByteArray &header);
static QString headerValue(const QString &unfolded, const QString &name);
static QString headerParam(const QString &unfolded, const QString &name, const QString &param);

// Does every leaf of this message carry its content?
//
// The store keeps a message as a skeleton file: all part headers are written
// out, and the bodies it has fetched live beside it in a directory named after
// the file, one file per part, named by the part's position in the tree ("2",
// "1.2", "1.1.1"). A single-part message keeps its body in the skeleton itself.
// A part that was fetched only in part is marked in the skeleton, and that mark
// is what the framework itself goes by when it decides whether it can hand the
// content out. So a leaf counts as here when there is a body for it — inline or
// beside the file — and it carries no such mark.
//
// Deliberately done on the files instead of asking the framework for the parsed
// message. The package is built against one framework version and installed on
// devices carrying another; metadata-only loads survive that, but walking the
// part tree of a stored message crashes the app on the newer devices (measured:
// every attempt to open a mail died in the loader). Reading files and cutting
// them at their boundaries has no ABI to get wrong.
static bool mimeLeavesPresent(const QByteArray &mime, const QString &loc,
                              const QString &partsDir, int depth, int *leaves, int *here)
{
    if (depth > 12) return false;

    int sep = mime.indexOf("\r\n\r\n"); int seplen = 4;
    if (sep < 0) { sep = mime.indexOf("\n\n"); seplen = 2; }
    const QByteArray header = sep >= 0 ? mime.left(sep) : mime;
    const QByteArray body   = sep >= 0 ? mime.mid(sep + seplen) : QByteArray();

    const QString h = unfoldHeaders(header);
    const QString ctype = headerValue(h, QStringLiteral("content-type"))
                          .section(';', 0, 0).trimmed().toLower();
    const bool partial = !headerValue(h, QStringLiteral("x-qmf-internal-partial-content"))
                          .isEmpty();

    if (ctype.startsWith(QStringLiteral("multipart/"))) {
        const QString bnd = headerParam(h, QStringLiteral("content-type"),
                                        QStringLiteral("boundary"));
        if (bnd.isEmpty()) return false;
        const QByteArray delim = "--" + bnd.toUtf8();
        QList<QByteArray> chunks;
        QByteArray cur;
        bool started = false;
        for (const QByteArray &lineRaw : body.split('\n')) {
            QByteArray line = lineRaw;
            if (line.endsWith('\r')) line.chop(1);
            if (line.startsWith(delim)) {
                if (started && !cur.isEmpty()) chunks.append(cur);
                cur.clear();
                started = true;
                if (line == delim + "--") break;   // closing delimiter
                continue;
            }
            if (started) { cur.append(lineRaw); cur.append('\n'); }
        }
        if (chunks.isEmpty()) return false;   // structure known, nothing in it
        bool all = true;
        for (int i = 0; i < chunks.size(); ++i) {
            const QString child = (loc.isEmpty() ? QString() : loc + QLatin1Char('.'))
                                  + QString::number(i + 1);
            if (!mimeLeavesPresent(chunks.at(i), child, partsDir, depth + 1, leaves, here))
                all = false;
        }
        return all;
    }

    ++(*leaves);
    bool haveBody = !body.trimmed().isEmpty();
    if (!haveBody && !loc.isEmpty() && !partsDir.isEmpty())
        haveBody = QFileInfo(partsDir + QLatin1Char('/') + loc).size() > 0;
    const bool present = haveBody && !partial;
    if (present) ++(*here);
    return present;
}

// Read the stored message, but never more of it than makes sense to look at.
// A skeleton is small by nature, so past this size the question is settled.
static const qint64 kSkeletonCeiling = 24LL * 1024 * 1024;

// Is every part of this message on the device?
//
// The store's own marks cannot answer that. "Content available" and "partial
// content available" are set together on every incoming message — and for a
// multipart mail the first one is set as soon as the structure is known, long
// before a single part body has been fetched. The "unloaded data" mark this
// check used to rest on says something else entirely: the store sets it as soon
// as a message HAS content on disk that a metadata object did not load, and it
// is never cleared. The check was therefore not just useless but inverted: it
// answered "not complete" precisely because something was there, so every open
// asked the server for the message again. That is not merely wasteful — a
// re-fetch of a message the server no longer keeps makes the store drop the
// local copy, which is how messages disappeared while they were being read.
bool GpgEngine::contentComplete(int messageId)
{
    QMailMessageId mid(static_cast<quint64>(messageId));
    if (!mid.isValid()) return false;
    if (m_contentComplete.contains(static_cast<quint64>(messageId))) return true;

    QMailMessageMetaData meta(mid);           // metadata only — safe across versions
    if (meta.status() & QMailMessage::Removed) return false;

    const QString path = messageFilePath(messageId);
    if (path.isEmpty()) return false;
    QFileInfo fi(path);
    if (!fi.exists()) return false;
    if (fi.size() > kSkeletonCeiling) {
        m_contentComplete.insert(static_cast<quint64>(messageId));
        return true;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray raw = f.readAll();
    f.close();

    int leaves = 0, here = 0;
    const bool complete = mimeLeavesPresent(raw, QString(), path + QStringLiteral("-parts"),
                                            0, &leaves, &here) && leaves > 0;
    if (complete) m_contentComplete.insert(static_cast<quint64>(messageId));
    return complete;
}

QString GpgEngine::contentState(int messageId)
{
    QMailMessageId mid(static_cast<quint64>(messageId));
    if (!mid.isValid()) return QStringLiteral("invalid");
    QMailMessageMetaData meta(mid);
    QString out = QStringLiteral("full=%1 partial=%2 size=%3 atts=%4 status=%5")
            .arg(meta.contentAvailable() ? 1 : 0)
            .arg(meta.partialContentAvailable() ? 1 : 0)
            .arg(meta.size())
            .arg((meta.status() & QMailMessage::HasAttachments) ? 1 : 0)
            .arg(meta.status());
    // What is actually on disk, and what the parts say about themselves. The
    // flags above proved unable to tell a complete message from a skeleton, so
    // the log carries the evidence the decision is really made on.
    const QString path = messageFilePath(messageId);
    if (!path.isEmpty()) out += QStringLiteral(" file=%1").arg(QFileInfo(path).size());
    out += QStringLiteral(" parts=%1").arg(partState(messageId));
    return out;
}

// Part-by-part account of a message: how many leaves its stored MIME tree has
// and how many of them carry a body. Kept apart from contentComplete() so the
// log can show the reasoning without the decision depending on a string.
QString GpgEngine::partState(int messageId)
{
    const QString path = messageFilePath(messageId);
    if (path.isEmpty()) return QStringLiteral("nofile");
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QStringLiteral("unreadable");
    const QByteArray raw = f.read(kSkeletonCeiling);
    f.close();
    int leaves = 0, here = 0;
    const bool all = mimeLeavesPresent(raw, QString(), path + QStringLiteral("-parts"),
                                       0, &leaves, &here);
    return QStringLiteral("leaves=%1 here=%2 complete=%3")
            .arg(leaves).arg(here).arg(all ? 1 : 0);
}

// What the store knows about a folder from the server side. A folder sync
// hands the server the last word over the local copies, so before asking for
// one the log should say what was at stake: how many messages the server
// announced, and how many undiscovered ones it still has.
QString GpgEngine::folderServerState(int folderId)
{
    QMailFolderId fid(static_cast<quint64>(folderId));
    if (!fid.isValid()) return QStringLiteral("invalid");
    QMailFolder f(fid);
    return QStringLiteral("path=%1 servercount=%2 undiscovered=%3 status=0x%4")
            .arg(f.path())
            .arg(f.serverCount())
            .arg(f.serverUndiscoveredCount())
            .arg(QString::number(f.status(), 16));
}

// How much a folder sync would put at stake: the number of stored messages a
// server-side "this folder is empty" would take with it. Deliberately the same
// key the retrieval strategy purges with, so this counts what would really be
// lost and not merely what a list happens to show (a list model is paged and
// asynchronous, and the decision has to be made before anything is on screen).
int GpgEngine::folderMessageCount(int folderId)
{
    QMailFolderId fid(static_cast<quint64>(folderId));
    if (!fid.isValid()) return 0;
    return QMailStore::instance()->countMessages(QMailDisconnected::sourceKey(fid));
}

// How many messages the server last announced for this folder. Zero means
// either "the server says the folder is empty" or "we have never asked" — the
// two cannot be told apart here, which is exactly why a folder that holds
// local messages and has a zero here must not be synced without asking.
int GpgEngine::folderServerCount(int folderId)
{
    QMailFolderId fid(static_cast<quint64>(folderId));
    if (!fid.isValid()) return 0;
    return QMailFolder(fid).serverCount();
}

QVariantMap GpgEngine::folderLabel(int folderId)
{
    QVariantMap m;
    QMailFolderId fid(static_cast<quint64>(folderId));
    if (!fid.isValid()) return m;
    const QMailFolder f(fid);
    QString name = f.displayName();
    if (name.isEmpty()) name = f.path();
    // Same numbering as EmailFolder.FolderType on the QML side.
    int type = 1;
    const QMailAccount acc(f.parentAccountId());
    if (acc.standardFolder(QMailFolder::InboxFolder) == fid) type = 2;
    else if (acc.standardFolder(QMailFolder::OutboxFolder) == fid) type = 3;
    else if (acc.standardFolder(QMailFolder::SentFolder) == fid) type = 4;
    else if (acc.standardFolder(QMailFolder::DraftsFolder) == fid) type = 5;
    else if (acc.standardFolder(QMailFolder::TrashFolder) == fid) type = 6;
    else if (acc.standardFolder(QMailFolder::JunkFolder) == fid) type = 7;
    m.insert(QStringLiteral("name"), name);
    m.insert(QStringLiteral("type"), type);
    return m;
}

// The app's own deletions, announced before they happen. Everything else that
// disappears from the store came from the server side, and the user is told
// about it — see the listener in the constructor.
void GpgEngine::noteOwnDelete(int messageId)
{
    m_ownDeletes.insert(static_cast<quint64>(messageId),
                        QDateTime::currentMSecsSinceEpoch());
}

void GpgEngine::noteOwnDeletes()
{
    m_ownDeleteWindow = QDateTime::currentMSecsSinceEpoch() + 30000;
}

bool GpgEngine::contentAvailable(int messageId)
{
    QMailMessageId mid(static_cast<quint64>(messageId));
    if (!mid.isValid()) return false;
    // Metadata-only load (lightweight, same as the list models use). Does NOT pull
    // the body or re-render — unlike a full QMailMessage(id), which freezes the GUI.
    QMailMessageMetaData meta(mid);
    return meta.contentAvailable();
}

void GpgEngine::extendKey(const QString &fingerprint, const QString &expiry,
                          const QString &passphrase)
{
    const QString exp = expiry.trimmed().isEmpty() ? QStringLiteral("2y") : expiry.trimmed();
    const unsigned long secs = expirySpecToSeconds(exp);

    OnePassphraseProvider pp(passphrase);
    std::unique_ptr<GpgME::Context> ctx = makeCtx(&pp);
    if (!ctx) { emit keyOpFinished(false, QStringLiteral("GPGME context unavailable.")); return; }

    GpgME::Error kerr;
    const GpgME::Key key = ctx->key(fingerprint.toUtf8().constData(), kerr, false);
    if (kerr || key.isNull()) {
        emit keyOpFinished(false, QStringLiteral("Key not found."));
        return;
    }
    // Primary key first, then all subkeys (SetExpireAllSubkeys = gpg's "*").
    GpgME::Error err = ctx->setExpire(key, secs);
    if (!err)
        ctx->setExpire(key, secs, std::vector<GpgME::Subkey>(),
                       GpgME::Context::SetExpireAllSubkeys);

    if (!err) { emit keyOpFinished(true, QStringLiteral("Validity extended.")); emit keysChanged(); }
    else       emit keyOpFinished(false, friendlyGpgError(err));
}

// Path of gpg's auto-generated revocation certificate for this key.
static QString revocCertPath(const QString &fingerprint)
{
    return keyringHome() + QStringLiteral("/openpgp-revocs.d/")
           + fingerprint.toUpper() + QStringLiteral(".rev");
}

bool GpgEngine::hasRevocationCert(const QString &fingerprint)
{
    return QFileInfo::exists(revocCertPath(fingerprint));
}

QString GpgEngine::saveRevocationCert(const QString &fingerprint)
{
    const QString rev = revocCertPath(fingerprint);
    if (!QFileInfo::exists(rev)) return QString();
    QFile in(rev);
    if (!in.open(QIODevice::ReadOnly)) return QString();
    const QByteArray data = in.readAll();   // keep gpg's protective leading colon
    in.close();
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (dir.isEmpty()) dir = QDir::homePath() + QStringLiteral("/Documents");
    QDir().mkpath(dir);
    const QString path = dir + QStringLiteral("/sfmail-") + fingerprint.right(16)
                       + QStringLiteral("-revocation.asc");
    return writeBackupFile(path, data) ? path : QString();
}

void GpgEngine::revokeKey(const QString &fingerprint)
{
    const QString rev = revocCertPath(fingerprint);
    if (!QFileInfo::exists(rev)) {
        emit keyOpFinished(false, QStringLiteral("No revocation certificate on file for this key "
                                                 "(only keys generated in the app have one)."));
        return;
    }
    QFile in(rev);
    if (!in.open(QIODevice::ReadOnly)) { emit keyOpFinished(false, QStringLiteral("Cannot read revocation cert.")); return; }
    QByteArray data = in.readAll();
    in.close();
    // Remove gpg's protective leading colon (":-----BEGIN…") so it actually applies.
    data.replace(QByteArray(":-----BEGIN"), QByteArray("-----BEGIN"));
    QGpgME::Protocol *pg = QGpgME::openpgp();
    std::unique_ptr<QGpgME::ImportJob> job(pg ? pg->importJob() : nullptr);
    if (!job) { emit keyOpFinished(false, QStringLiteral("GPGME context unavailable.")); return; }
    configureJob(job.get());
    const GpgME::Error err = job->exec(data).error();
    if (!err) {
        emit keyOpFinished(true, QStringLiteral("Key revoked. Publish it now so others stop using it."));
        emit keysChanged();
    } else {
        emit keyOpFinished(false, friendlyGpgError(err));
    }
}

void GpgEngine::publishKey(const QString &fingerprint)
{
    const QString armored = exportPublicKey(fingerprint);
    if (armored.isEmpty()) { emit keyOpFinished(false, QStringLiteral("Could not export the public key.")); return; }
    if (!m_nam) m_nam = new QNetworkAccessManager(this);
    QNetworkRequest req(QUrl(QStringLiteral("https://keys.openpgp.org/vks/v1/upload")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QJsonObject obj;
    obj.insert(QStringLiteral("keytext"), armored);
    const QByteArray body = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    QNetworkReply *rep = m_nam->post(req, body);
    connect(rep, &QNetworkReply::finished, this, [this, rep]() {
        const int code = rep->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray resp = rep->readAll();
        const QNetworkReply::NetworkError nerr = rep->error();
        rep->deleteLater();
        if (nerr == QNetworkReply::NoError && code == 200) {
            emit keyOpFinished(true, QStringLiteral("Uploaded to keys.openpgp.org. To make your "
                "e-mail address searchable there, open the verification mail they send you."));
            emit keysChanged();
        } else {
            emit keyOpFinished(false, QStringLiteral("Upload failed (HTTP %1): %2")
                               .arg(code).arg(QString::fromUtf8(resp).left(200)));
        }
    });
}

// Capability text of one subkey ("sign, encrypt, …").
static QString subkeyCaps(const GpgME::Subkey &sk)
{
    QStringList c;
    if (sk.canSign()) c << QStringLiteral("sign");
    if (sk.canEncrypt()) c << QStringLiteral("encrypt");
    if (sk.canCertify()) c << QStringLiteral("certify");
    if (sk.canAuthenticate()) c << QStringLiteral("authenticate");
    return c.join(QStringLiteral(", "));
}

QVariantMap GpgEngine::keyDetails(const QString &fingerprint)
{
    QVariantMap m;
    std::unique_ptr<GpgME::Context> ctx = makeCtx();
    if (!ctx) return m;
    ctx->setKeyListMode(GpgME::Local | GpgME::WithSecret);

    QStringList uids;
    QVariantList subkeys;
    bool hasSecret = false;
    GpgME::Error kerr;
    const GpgME::Key key = ctx->key(fingerprint.toUtf8().constData(), kerr, false);
    if (!kerr && !key.isNull()) {
        hasSecret = key.hasSecret();
        m[QStringLiteral("revoked")] = key.isRevoked();
        m[QStringLiteral("expired")] = key.isExpired();
        // Aggregate capabilities of the whole key (primary + subkeys).
        QStringList caps;
        if (key.canSign()) caps << QStringLiteral("sign");
        if (key.canEncrypt()) caps << QStringLiteral("encrypt");
        if (key.canCertify()) caps << QStringLiteral("certify");
        if (key.canAuthenticate()) caps << QStringLiteral("authenticate");
        m[QStringLiteral("caps")] = caps.join(QStringLiteral(", "));
        const std::vector<GpgME::Subkey> sks = key.subkeys();
        for (size_t i = 0; i < sks.size(); ++i) {
            const GpgME::Subkey &sk = sks[i];
            if (i == 0) {   // primary key → top-level fields
                m[QStringLiteral("keyId")] = QString::fromUtf8(sk.keyID() ? sk.keyID() : "");
                m[QStringLiteral("fingerprint")] = QString::fromUtf8(sk.fingerprint() ? sk.fingerprint() : "");
                m[QStringLiteral("bits")] = QString::number(sk.length());
                m[QStringLiteral("algo")] = QString::fromUtf8(sk.publicKeyAlgorithmAsString());
                m[QStringLiteral("created")] = keyEpochDate(sk.creationTime());
                m[QStringLiteral("expires")] = sk.neverExpires() ? QStringLiteral("never")
                                                                 : keyEpochDate(sk.expirationTime());
                continue;
            }
            QVariantMap s;
            s[QStringLiteral("keyId")] = QString::fromUtf8(sk.keyID() ? sk.keyID() : "");
            s[QStringLiteral("fpr")] = QString::fromUtf8(sk.fingerprint() ? sk.fingerprint() : "");
            s[QStringLiteral("bits")] = QString::number(sk.length());
            s[QStringLiteral("algo")] = QString::fromUtf8(sk.publicKeyAlgorithmAsString());
            s[QStringLiteral("created")] = keyEpochDate(sk.creationTime());
            s[QStringLiteral("expires")] = sk.neverExpires() ? QStringLiteral("never")
                                                             : keyEpochDate(sk.expirationTime());
            s[QStringLiteral("caps")] = subkeyCaps(sk);
            s[QStringLiteral("revoked")] = sk.isRevoked();
            s[QStringLiteral("expired")] = sk.isExpired();
            subkeys.append(s);
        }
        for (const GpgME::UserID &u : key.userIDs()) {
            const QString us = QString::fromUtf8(u.id() ? u.id() : "").trimmed();
            if (!us.isEmpty() && !uids.contains(us)) uids << us;
        }
    }

    m[QStringLiteral("uids")] = uids;
    m[QStringLiteral("subkeys")] = subkeys;
    m[QStringLiteral("status")] = m.value(QStringLiteral("revoked")).toBool() ? QStringLiteral("REVOKED")
                                  : m.value(QStringLiteral("expired")).toBool() ? QStringLiteral("expired")
                                  : QStringLiteral("valid");
    m[QStringLiteral("hasSecret")] = hasSecret;
    m[QStringLiteral("armored")] = exportPublicKey(fingerprint);
    return m;
}

void GpgEngine::importKeyFile(const QString &path)
{
    QFile ffile(path);
    if (!ffile.open(QIODevice::ReadOnly)) {
        emit importFinished(false, 0, QStringLiteral("Cannot open key file"));
        return;
    }
    importKeyText(QString::fromUtf8(ffile.readAll()));
}

void GpgEngine::importKeyText(const QString &armored)
{
    QGpgME::Protocol *pg = QGpgME::openpgp();
    std::unique_ptr<QGpgME::ImportJob> job(pg ? pg->importJob() : nullptr);
    if (!job) { emit importFinished(false, 0, QStringLiteral("GPGME context unavailable.")); return; }
    configureJob(job.get());
    const GpgME::ImportResult r = job->exec(armored.toUtf8());
    const GpgME::Error err = r.error();
    if (!err) {
        const int imported = r.numImported() + r.numSecretKeysImported() + r.numUnchanged();
        emit importFinished(true, imported, QString());
        emit keysChanged();
    } else {
        emit importFinished(false, 0, friendlyGpgError(err));
    }
}

// keys.openpgp.org ONLY — it serves a key by-email only when that address is
// VERIFIED on the key, so the email lookup is authoritative (essential for the
// "a different key is published for this address" warning to be trustworthy).
static QStringList keyserverUrls(const QString &query)
{
    QStringList urls;
    const QString q = query.trimmed();
    if (q.contains(QLatin1Char('@'))) {
        urls << QStringLiteral("https://keys.openpgp.org/vks/v1/by-email/")
                + QString::fromUtf8(QUrl::toPercentEncoding(q));
    } else {
        QString hex = q;
        hex.remove(QStringLiteral("0x"), Qt::CaseInsensitive);
        hex.remove(QLatin1Char(' '));
        hex = hex.toUpper();
        urls << (hex.length() >= 40
                     ? QStringLiteral("https://keys.openpgp.org/vks/v1/by-fingerprint/") + hex
                     : QStringLiteral("https://keys.openpgp.org/vks/v1/by-keyid/") + hex);
    }
    return urls;
}

void GpgEngine::httpGetFirst(const QStringList &urls, int idx, std::function<void(QByteArray)> cb)
{
    if (idx >= urls.size()) { cb(QByteArray()); return; }
    qWarning() << "[ks] get" << idx;
    if (!m_nam) m_nam = new QNetworkAccessManager(this);
    const QUrl target(urls[idx]);
    if (target.scheme().toLower() != QLatin1String("https")) {
        httpGetFirst(urls, idx + 1, cb);      // a key lookup is not for cleartext
        return;
    }
    QNetworkRequest req(target);
    // No product header: it would tell every keyserver which app (and therefore
    // which platform) asked. Qt's default is generic.
    req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    QNetworkReply *reply = m_nam->get(req);
    const QStringList u = urls; const int i = idx;
    // Qt 5.6 has no transfer timeout: without this a lookup on a network that
    // accepts the connection but never answers hangs until the TCP stack gives
    // up, and the UI says "searching" for minutes.
    QTimer *guard = new QTimer(reply);
    guard->setSingleShot(true);
    connect(guard, &QTimer::timeout, reply, [reply]() { reply->abort(); });
    guard->start(20000);
    // A keyserver answer is a key, not a stream. Anything larger is not one.
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got, qint64) {
        if (got > 1024 * 1024) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, u, i, cb]() {
        const QByteArray data = reply->readAll();
        const bool ok = reply->error() == QNetworkReply::NoError
                        && reply->url().scheme().toLower() == QLatin1String("https")
                        && data.size() <= 1024 * 1024
                        && data.contains("BEGIN PGP PUBLIC KEY BLOCK");
        reply->deleteLater();
        if (ok) cb(data);
        else    httpGetFirst(u, i + 1, cb);
    });
}

// Inspect an armored key WITHOUT importing it. Returns ALL contained key-ids —
// the primary AND every subkey (a message is encrypted to the ENCRYPTION SUBKEY,
// whose id differs from the primary, so we must match against subkeys too).
// keyIds[0] is the primary.
static void showKeyInfo(const QByteArray &armored, QStringList *keyIds, QString *uids, QString *primaryFpr)
{
    keyIds->clear(); *uids = QString(); *primaryFpr = QString();
    // List the keys contained in the data WITHOUT importing anything.
    GpgME::Data din(armored.constData(), static_cast<size_t>(armored.size()), false);
    QStringList us;
    for (const GpgME::Key &key : din.toKeys(GpgME::OpenPGP)) {
        const std::vector<GpgME::Subkey> sks = key.subkeys();
        for (size_t i = 0; i < sks.size(); ++i) {
            const GpgME::Subkey &sk = sks[i];
            const QString k = QString::fromUtf8(sk.keyID() ? sk.keyID() : "");
            if (!k.isEmpty()) keyIds->append(k.toUpper());
            if (i == 0 && primaryFpr->isEmpty() && sk.fingerprint())
                *primaryFpr = QString::fromUtf8(sk.fingerprint()).toUpper();
        }
        for (const GpgME::UserID &u : key.userIDs())
            if (u.id() && *u.id()) us << QString::fromUtf8(u.id());
    }
    *uids = us.join(QStringLiteral("; "));
}

void GpgEngine::resolveMissingKey(const QString &wantedKeyId, const QString &email)
{
    emit keyFetchStarted();
    QString wanted = wantedKeyId;
    wanted.remove(QStringLiteral("0x"), Qt::CaseInsensitive);
    wanted = wanted.remove(QLatin1Char(' ')).toUpper();
    const QString em = email.trimmed();
    if (wanted.isEmpty() && em.isEmpty()) { emit keyFetchFinished(false, QStringLiteral("Nothing to look up.")); return; }

    // SECURITY: we NEVER auto-import. Whatever we find, we stash it and report
    // it (key-id, fingerprint, UIDs, and whether it actually contains the key
    // this message used) so the user can verify and decide.
    auto present = [this, wanted](const QByteArray &data) {
        QStringList ids; QString uids, fpr;
        showKeyInfo(data, &ids, &uids, &fpr);
        const QString primary = ids.isEmpty() ? QString() : ids.first();
        bool matches = false;
        for (const QString &id : ids)
            if (id.compare(wanted, Qt::CaseInsensitive) == 0) { matches = true; break; }
        m_pendingKeyArmored = data;
        m_pendingKeyId = primary;
        emit keyCandidate(primary, uids, matches, fpr);
    };

    auto tryEmail = [this, wanted, em, present]() {
        if (em.isEmpty() || !em.contains(QLatin1Char('@'))) {
            emit keyFetchFinished(false,
                QStringLiteral("Key 0x%1 is not published on keys.openpgp.org.").arg(wanted));
            return;
        }
        httpGetFirst(keyserverUrls(em), 0, [this, wanted, em, present](QByteArray edata) {
            if (edata.isEmpty())
                emit keyFetchFinished(false,
                    QStringLiteral("Neither key 0x%1 nor address %2 is published on keys.openpgp.org.").arg(wanted, em));
            else
                present(edata);
        });
    };

    if (wanted.isEmpty()) { tryEmail(); return; }
    httpGetFirst(keyserverUrls(wanted), 0, [this, present, tryEmail](QByteArray data) {
        if (!data.isEmpty()) present(data);
        else tryEmail();
    });
}

void GpgEngine::importPendingKey()
{
    if (m_pendingKeyArmored.isEmpty()) { emit keyFetchFinished(false, QStringLiteral("Nothing to import.")); return; }
    const QByteArray a = m_pendingKeyArmored;
    m_pendingKeyArmored.clear();
    importKeyText(QString::fromUtf8(a));   // emits importFinished + keysChanged
    emit keyFetchFinished(true, QStringLiteral("The other key was imported."));
}

// Inspect a public key WITHOUT importing (show-only). Returns a map with keyId,
// fpr (primary), uids, emails[], created/expires/algo/bits and revoked/expired.
// Empty map if no public key could be read.
static QVariantMap inspectArmoredKey(const QByteArray &armored)
{
    QVariantMap m;
    GpgME::Data din(armored.constData(), static_cast<size_t>(armored.size()), false);

    // EVERY key in the block, not just the first: importing is all-or-nothing,
    // so a dialog that showed only the first key would have the user confirm one
    // key and store another. The extra keys are listed in "others".
    QStringList uids, emails;
    QVariantList others;
    bool havePub = false;
    for (const GpgME::Key &key : din.toKeys(GpgME::OpenPGP)) {
        const GpgME::Subkey pk = key.subkey(0);
        if (pk.isNull()) continue;
        if (havePub) {
            QVariantMap o;
            o[QStringLiteral("fpr")] = QString::fromUtf8(pk.fingerprint() ? pk.fingerprint() : "").toUpper();
            QStringList ou;
            for (const GpgME::UserID &u : key.userIDs()) {
                const QString us = QString::fromUtf8(u.id() ? u.id() : "");
                if (!us.isEmpty() && !ou.contains(us)) ou << us;
            }
            o[QStringLiteral("uids")] = ou.join(QStringLiteral("; "));
            o[QStringLiteral("revoked")] = key.isRevoked();
            o[QStringLiteral("expired")] = key.isExpired();
            others.append(o);
            continue;
        }
        havePub = true;
        m[QStringLiteral("keyId")] = QString::fromUtf8(pk.keyID() ? pk.keyID() : "");
        m[QStringLiteral("fpr")] = QString::fromUtf8(pk.fingerprint() ? pk.fingerprint() : "").toUpper();
        m[QStringLiteral("bits")] = QString::number(pk.length());
        m[QStringLiteral("algo")] = QString::fromUtf8(pk.publicKeyAlgorithmAsString());
        m[QStringLiteral("created")] = keyEpochDate(pk.creationTime());
        m[QStringLiteral("expires")] = pk.neverExpires() ? QStringLiteral("never")
                                                         : keyEpochDate(pk.expirationTime());
        bool expired = key.isExpired() || pk.isExpired();
        // The listing flags can lag for keys not in the keyring → also check the date.
        if (!pk.neverExpires() && pk.expirationTime() > 0
            && pk.expirationTime() < QDateTime::currentMSecsSinceEpoch() / 1000)
            expired = true;
        m[QStringLiteral("revoked")] = key.isRevoked() || pk.isRevoked();
        m[QStringLiteral("expired")] = expired;
        for (const GpgME::UserID &u : key.userIDs()) {
            const QString us = QString::fromUtf8(u.id() ? u.id() : "");
            if (us.isEmpty() || uids.contains(us)) continue;
            uids << us;
            const QString email = QString::fromUtf8(u.email() ? u.email() : "").toLower();
            if (!email.isEmpty() && !emails.contains(email)) emails << email;
        }
    }

    if (!havePub) return QVariantMap();
    m[QStringLiteral("uids")] = uids.join(QStringLiteral("; "));
    m[QStringLiteral("emails")] = emails;
    m[QStringLiteral("others")] = others;
    m[QStringLiteral("count")] = others.size() + 1;
    return m;
}

// Does this block carry a PRIVATE key? The import from a message is for the
// sender's public key; a secret key slipped in with it would become an
// identity of the user's own, one the app then encrypts the user's mail to.
// Every packet is looked at, not just the label or the first one: an armour
// header can say "PUBLIC" over anything, and a public key can be followed by
// a secret one (RFC 4880 section 4.2 for the packet framing).
static QByteArray dearmorAll(const QByteArray &raw)
{
    QByteArray out;
    int pos = 0;
    while ((pos = raw.indexOf("-----BEGIN PGP ", pos)) >= 0) {
        int body = raw.indexOf("\n\n", pos);
        const int bodyCrlf = raw.indexOf("\r\n\r\n", pos);
        if (bodyCrlf >= 0 && (body < 0 || bodyCrlf < body)) body = bodyCrlf + 2;
        const int endMark = raw.indexOf("-----END PGP ", pos);
        if (body < 0 || endMark < 0 || body > endMark) break;
        QByteArray b64;
        for (const QByteArray &line : raw.mid(body, endMark - body).split('\n')) {
            const QByteArray l = line.trimmed();
            if (l.startsWith('=')) break;                     // CRC24 line
            b64 += l;
        }
        out += QByteArray::fromBase64(b64);
        pos = endMark + 13;
    }
    return out;
}

static bool packetsContainSecret(const QByteArray &d)
{
    int i = 0;
    for (int guard = 0; guard < 4096 && i < d.size(); ++guard) {
        const unsigned char h = static_cast<unsigned char>(d.at(i));
        if (!(h & 0x80)) return false;                      // not OpenPGP framing
        int tag;
        qint64 len = -1;
        int hdr = 1;
        bool partial = false;
        if (h & 0x40) {                                     // new format
            tag = h & 0x3f;
            if (i + 1 >= d.size()) return tag == 5 || tag == 7;
            const unsigned char l0 = static_cast<unsigned char>(d.at(i + 1));
            if (l0 < 192) { len = l0; hdr = 2; }
            else if (l0 < 224) {
                if (i + 2 >= d.size()) return tag == 5 || tag == 7;
                len = ((l0 - 192) << 8) + static_cast<unsigned char>(d.at(i + 2)) + 192; hdr = 3;
            } else if (l0 == 255) {
                if (i + 5 >= d.size()) return tag == 5 || tag == 7;
                len = (qint64(static_cast<unsigned char>(d.at(i + 2))) << 24)
                    | (static_cast<unsigned char>(d.at(i + 3)) << 16)
                    | (static_cast<unsigned char>(d.at(i + 4)) << 8)
                    |  static_cast<unsigned char>(d.at(i + 5));
                hdr = 6;
            } else { len = qint64(1) << (l0 & 0x1f); hdr = 2; partial = true; }
        } else {                                            // old format
            tag = (h >> 2) & 0x0f;
            const int lt = h & 0x03;
            if (lt == 3) return tag == 5 || tag == 7;       // runs to the end
            const int n = lt == 0 ? 1 : lt == 1 ? 2 : 4;
            if (i + n >= d.size()) return tag == 5 || tag == 7;
            len = 0;
            for (int k = 1; k <= n; ++k) len = (len << 8) | static_cast<unsigned char>(d.at(i + k));
            hdr = 1 + n;
        }
        if (tag == 5 || tag == 7) return true;              // secret key / subkey
        if (partial) return false;       // key material is never partial-length
        i += hdr + int(qMin<qint64>(len, d.size()));
    }
    return false;
}

static bool carriesSecretKey(const QByteArray &raw)
{
    if (raw.contains("PRIVATE KEY BLOCK")) return true;
    if (raw.contains("-----BEGIN PGP ")) return packetsContainSecret(dearmorAll(raw));
    return packetsContainSecret(raw);                         // binary
}

void GpgEngine::inspectKeyForImport(const QString &armored, const QString &senderEmail)
{
    const QByteArray raw = armored.toUtf8();
    if (carriesSecretKey(raw)) {
        emit importFinished(false, 0, QStringLiteral("This block contains a private key. "
                            "Keys from messages are imported as public keys only — "
                            "a private key never belongs in a mail."));
        return;
    }
    QVariantMap info = inspectArmoredKey(raw);
    if (info.isEmpty() || info.value(QStringLiteral("fpr")).toString().isEmpty()) {
        emit importFinished(false, 0, QStringLiteral("No readable PGP public key in this message."));
        return;
    }
    const QString fpr = info.value(QStringLiteral("fpr")).toString().toUpper();

    // Does this key actually belong to the mail's SENDER? A PGP key attachment can
    // carry ANY identity, so we cross-check the key's UID addresses against the
    // From address. senderEmail may be "Name <addr>" → extract the bare address.
    QString sender = senderEmail.trimmed().toLower();
    const int lt = sender.indexOf(QLatin1Char('<'));
    if (lt >= 0) {
        const int gt = sender.indexOf(QLatin1Char('>'), lt + 1);
        if (gt > lt) sender = sender.mid(lt + 1, gt - lt - 1).trimmed();
    }
    info[QStringLiteral("senderEmail")] = sender;
    info[QStringLiteral("senderKnown")] = !sender.isEmpty();
    info[QStringLiteral("senderMatches")] =
        !sender.isEmpty() && info.value(QStringLiteral("emails")).toStringList().contains(sender);

    // Do we already have THIS exact key?
    bool inKeyring = false;
    for (const QVariant &v : publicKeys(fpr)) {
        if (v.toMap().value(QStringLiteral("fingerprint")).toString().toUpper() == fpr) { inKeyring = true; break; }
    }
    info[QStringLiteral("inKeyring")] = inKeyring;

    // Is a DIFFERENT key already stored for one of this key's addresses? That is the
    // risky case (a stale/forged key being re-added) → the UI must ask, not import.
    QVariantList conflicts;
    QSet<QString> seen;
    const QStringList emails = info.value(QStringLiteral("emails")).toStringList();
    for (const QString &em : emails) {
        for (const QVariant &v : publicKeys(em)) {
            const QVariantMap k = v.toMap();
            const QString kf = k.value(QStringLiteral("fingerprint")).toString().toUpper();
            if (kf.isEmpty() || kf == fpr || seen.contains(kf)) continue;
            seen.insert(kf);
            QVariantMap c;
            c[QStringLiteral("fpr")] = kf;
            c[QStringLiteral("keyId")] = k.value(QStringLiteral("keyId"));
            c[QStringLiteral("uid")] = k.value(QStringLiteral("uid"));
            c[QStringLiteral("email")] = em;
            c[QStringLiteral("revoked")] = k.value(QStringLiteral("revoked"));
            c[QStringLiteral("expired")] = k.value(QStringLiteral("expired"));
            conflicts.append(c);
        }
    }
    info[QStringLiteral("conflicts")] = conflicts;
    info[QStringLiteral("valid")] = !info.value(QStringLiteral("revoked")).toBool()
                                 && !info.value(QStringLiteral("expired")).toBool();

    m_pendingKeyArmored = raw;
    m_pendingKeyId = info.value(QStringLiteral("keyId")).toString();
    emit keyImportCandidate(info);
}

void GpgEngine::inspectKeyFileForImport(const QString &path, const QString &senderEmail)
{
    QString p = path;
    if (p.startsWith(QStringLiteral("file://"))) p = p.mid(7);
    QFile f(p);
    if (!f.open(QIODevice::ReadOnly)) {
        emit importFinished(false, 0, QStringLiteral("Cannot open key file"));
        return;
    }
    const QByteArray data = f.readAll();
    // Binary files must be checked as bytes: the UTF-8 round trip below would
    // change them.
    if (carriesSecretKey(data)) {
        emit importFinished(false, 0, QStringLiteral("This file contains a private key. "
                            "Keys from messages are imported as public keys only."));
        return;
    }
    inspectKeyForImport(QString::fromUtf8(data), senderEmail);
}

void GpgEngine::deleteKey(const QString &fingerprint, bool deleteSecret)
{
    std::unique_ptr<GpgME::Context> ctx = makeCtx();
    if (!ctx) { emit keyDeleted(false, QStringLiteral("GPGME context unavailable.")); return; }
    GpgME::Error kerr;
    const GpgME::Key key = ctx->key(fingerprint.toUtf8().constData(), kerr, false);
    if (kerr || key.isNull()) {
        emit keyDeleted(false, QStringLiteral("Key not found."));
        return;
    }
    // Secret deletion needs DeleteForce (gpg runs in batch mode → --yes); the
    // flags overload is our backport of the gpgme 1.20 C++ API (see stack build).
    const GpgME::Error err = deleteSecret
        ? ctx->deleteKey(key, static_cast<unsigned int>(GpgME::Context::DeleteAllowSecret
                                                        | GpgME::Context::DeleteForce))
        : ctx->deleteKey(key, false);
    if (!err) { emit keyDeleted(true, QString()); emit keysChanged(); }
    else       emit keyDeleted(false, friendlyGpgError(err));
}

// Create a fresh RSA-4096 OpenPGP key pair in the app keyring: primary cert,sign
// first, then an RSA-4096 encryption subkey. Asynchronous (gpg can take a while);
// each step uses loopback passphrase via stdin. New key lands in our own keyring
// → immediately usable, NO trust step needed (web-of-trust via fingerprint).
void GpgEngine::generateKey(const QString &name, const QString &email,
                            const QString &passphrase, const QString &expiry)
{
    if (!m_available) {
        emit keyGenFinished(false, QString(), QStringLiteral("gpg is not available"));
        return;
    }
    const QString trimmedName = name.trimmed();
    const QString trimmedMail = email.trimmed();
    const QString uid = trimmedName.isEmpty()
            ? trimmedMail
            : trimmedName + QStringLiteral(" <") + trimmedMail + QStringLiteral(">");
    const QString exp = expiry.trimmed().isEmpty() ? QStringLiteral("2y") : expiry.trimmed();
    const unsigned long expSecs = expirySpecToSeconds(exp);

    emit keyGenStarted();

    // Key generation takes a while — run it on a worker thread so the GUI never
    // blocks. Signals emitted from the worker are auto-queued to the UI thread.
    QtConcurrent::run([this, uid, expSecs, passphrase]() {
        // Values of GPGME_CREATE_SIGN/CERT/ENCR (stable C ABI; gpgme++ 1.18 has
        // no C++ enum for the quick-keygen flags yet).
        const unsigned int kCreateSign = 1, kCreateEncr = 2, kCreateCert = 4;

        OnePassphraseProvider pp(passphrase);
        std::unique_ptr<GpgME::Context> ctx = makeCtx(&pp);
        if (!ctx) { emit keyGenFinished(false, QString(), QStringLiteral("GPGME context unavailable.")); return; }

        // Step 1 — RSA-4096 primary key, usage cert,sign.
        const GpgME::KeyGenerationResult gr =
            ctx->createKeyEx(uid.toUtf8().constData(), "rsa4096",
                             0, expSecs, GpgME::Key(), kCreateSign | kCreateCert);
        if (gr.error()) {
            emit keyGenFinished(false, QString(), friendlyGpgError(gr.error()));
            return;
        }
        const QString fpr = QString::fromUtf8(gr.fingerprint() ? gr.fingerprint() : "");
        if (fpr.isEmpty()) {
            // Primary was created but we couldn't read its fingerprint back; the
            // key exists and is usable for signing — just refresh the list.
            emit keyGenFinished(true, QString(), QString());
            emit keysChanged();
            return;
        }

        // Step 2 — add an RSA-4096 encryption subkey to the just-made primary.
        GpgME::Error err, kerr;
        const GpgME::Key key = ctx->key(fpr.toUtf8().constData(), kerr, false);
        if (!kerr && !key.isNull())
            err = ctx->createSubkey(key, "rsa4096", 0, expSecs, kCreateEncr);
        else
            err = kerr;

        if (err) {
            // Primary is fine but the encryption subkey failed — report it so
            // the user can retry adding one rather than think nothing happened.
            emit keyGenFinished(false, fpr,
                QStringLiteral("Primary key created, but adding the encryption subkey failed: ")
                + friendlyGpgError(err));
            emit keysChanged();
            return;
        }
        emit keyGenFinished(true, fpr, QString());
        emit keysChanged();
    });
}

// Synchronous encrypt (+ optional sign) of raw bytes. armored result in *out.
// Everything stays in memory (gpgme data buffers) — no plaintext temp file.
bool GpgEngine::encryptRaw(const QStringList &recipientFingerprints, const QByteArray &plaintext,
                           const QString &signFingerprint, const QString &passphrase,
                           QByteArray *out, QString *errMsg)
{
    // Resolve recipient (and signing) keys; Key objects are context-independent.
    std::unique_ptr<GpgME::Context> kctx = makeCtx();
    if (!kctx) { if (errMsg) *errMsg = QStringLiteral("GPGME context unavailable."); return false; }

    std::vector<GpgME::Key> keys;
    for (const QString &fpr : recipientFingerprints) {
        GpgME::Error kerr;
        const GpgME::Key k = kctx->key(fpr.toUtf8().constData(), kerr, false);
        if (kerr || k.isNull()) {
            if (errMsg) *errMsg = QStringLiteral("Recipient key not found.");
            return false;
        }
        keys.push_back(k);
    }

    // ALWAYS_TRUST mirrors the previous --trust-model always: the user picked
    // the recipient keys explicitly, we don't gate on web-of-trust validity.
    QByteArray cipher;
    GpgME::Error err;
    if (signFingerprint.isEmpty()) {
        QGpgME::Protocol *pg = QGpgME::openpgp();
        std::unique_ptr<QGpgME::EncryptJob> job(pg ? pg->encryptJob(/*armor=*/true, false) : nullptr);
        if (!job) { if (errMsg) *errMsg = QStringLiteral("GPGME context unavailable."); return false; }
        configureJob(job.get());
        err = job->exec(keys, plaintext, /*alwaysTrust=*/true, cipher).error();
    } else {
        GpgME::Error kerr;
        const GpgME::Key sk = kctx->key(signFingerprint.toUtf8().constData(), kerr, true);
        if (kerr || sk.isNull()) {
            if (errMsg) *errMsg = QStringLiteral("Signing key not found.");
            return false;
        }
        OnePassphraseProvider pp(passphrase);
        QGpgME::Protocol *pg = QGpgME::openpgp();
        std::unique_ptr<QGpgME::SignEncryptJob> job(pg ? pg->signEncryptJob(/*armor=*/true, false) : nullptr);
        if (!job) { if (errMsg) *errMsg = QStringLiteral("GPGME context unavailable."); return false; }
        configureJob(job.get(), &pp);
        const std::pair<GpgME::SigningResult, GpgME::EncryptionResult> r =
            job->exec(std::vector<GpgME::Key>(1, sk), keys, plaintext, /*alwaysTrust=*/true, cipher);
        err = r.first.error() ? r.first.error() : r.second.error();
    }

    const bool ok = !err;
    if (ok && out) *out = cipher;
    if (!ok && errMsg) *errMsg = friendlyGpgError(err);
    return ok;
}

void GpgEngine::encrypt(const QStringList &recipientFingerprints, const QString &plaintext,
                        const QString &signFingerprint, const QString &passphrase)
{
    QByteArray out;
    QString err;
    bool ok = encryptRaw(recipientFingerprints, plaintext.toUtf8(), signFingerprint, passphrase, &out, &err);
    if (ok) emit encryptFinished(true, QString::fromUtf8(out), QString());
    else    emit encryptFinished(false, QString(), err);
}

// Common body of signRaw/clearSign: sign `data` with the given key in `mode`.
// On success fills *out (armored) and, if wanted, *micalgOut ("pgp-sha256"-
// style, derived from the ACTUAL hash the engine used — no guessing).
static bool signWithMode(const QByteArray &data, const QString &signFingerprint,
                         const QString &passphrase, GpgME::SignatureMode mode,
                         QByteArray *out, QString *micalgOut, QString *errMsg)
{
    std::unique_ptr<GpgME::Context> kctx = makeCtx();
    if (!kctx) { if (errMsg) *errMsg = QStringLiteral("GPGME context unavailable."); return false; }
    GpgME::Error kerr;
    const GpgME::Key sk = kctx->key(signFingerprint.toUtf8().constData(), kerr, true);
    if (kerr || sk.isNull()) {
        if (errMsg) *errMsg = QStringLiteral("Signing key not found.");
        return false;
    }

    OnePassphraseProvider pp(passphrase);
    QGpgME::Protocol *pg = QGpgME::openpgp();
    std::unique_ptr<QGpgME::SignJob> job(pg ? pg->signJob(/*armor=*/true, false) : nullptr);
    if (!job) { if (errMsg) *errMsg = QStringLiteral("GPGME context unavailable."); return false; }
    configureJob(job.get(), &pp);

    QByteArray sig;
    const GpgME::SigningResult sr =
        job->exec(std::vector<GpgME::Key>(1, sk), data, mode, sig);
    const bool ok = !sr.error();
    if (ok) {
        if (out) *out = sig;
        if (micalgOut) {
            *micalgOut = QStringLiteral("pgp-sha256");   // sane fallback
            const GpgME::CreatedSignature cs = sr.createdSignature(0);
            const char *h = cs.isNull() ? nullptr : cs.hashAlgorithmAsString();
            if (h) *micalgOut = QStringLiteral("pgp-") + QString::fromUtf8(h).toLower();
        }
    } else if (errMsg) {
        *errMsg = friendlyGpgError(sr.error());
    }
    return ok && out && !out->isEmpty();
}

// Synchronous DETACHED armored signature over raw bytes; *micalgOut receives
// the RFC 3156 micalg matching the hash the engine actually used.
bool GpgEngine::signRaw(const QByteArray &data, const QString &signFingerprint,
                        const QString &passphrase, QByteArray *out,
                        QString *micalgOut, QString *errMsg)
{
    return signWithMode(data, signFingerprint, passphrase, GpgME::Detached,
                        out, micalgOut, errMsg);
}

// Inline clear-text signature, NO encryption. Result via encryptFinished() so
// the QML inline-send flow is reused unchanged.
void GpgEngine::clearSign(const QString &text, const QString &signFingerprint,
                          const QString &passphrase)
{
    QByteArray out;
    QString err;
    if (signWithMode(text.toUtf8(), signFingerprint, passphrase, GpgME::Clearsigned,
                     &out, nullptr, &err))
        emit encryptFinished(true, QString::fromUtf8(out), QString());
    else
        emit encryptFinished(false, QString(), err);
}

// --- MIME parsing for the decrypted PGP/MIME payload -----------------------

static QByteArray decodeQuotedPrintable(const QByteArray &in)
{
    QByteArray out;
    for (int i = 0; i < in.size(); ++i) {
        char c = in.at(i);
        if (c == '=' && i + 2 < in.size()) {
            if (in.at(i + 1) == '\r' && in.at(i + 2) == '\n') { i += 2; continue; }  // soft break
            if (in.at(i + 1) == '\n') { i += 1; continue; }
            bool ok = false;
            int v = in.mid(i + 1, 2).toInt(&ok, 16);
            if (ok) { out.append(char(v)); i += 2; continue; }
        }
        out.append(c);
    }
    return out;
}

// Unfold RFC 822 headers: join continuation lines (those starting with WS) onto
// the previous line, so each logical header is one string.
static QString unfoldHeaders(const QByteArray &header)
{
    QString h = QString::fromUtf8(header);
    h.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    const QStringList raw = h.split('\n');
    QStringList logical;
    for (const QString &line : raw) {
        if ((line.startsWith(' ') || line.startsWith('\t')) && !logical.isEmpty())
            logical.last() += QStringLiteral(" ") + line.trimmed();
        else
            logical.append(line);
    }
    return logical.join('\n');
}

// Return the raw value of a header (everything after "Name:" up to newline),
// case-insensitive on the name. "" if absent.
static QString headerValue(const QString &unfolded, const QString &name)
{
    for (const QString &line : unfolded.split('\n')) {
        int c = line.indexOf(':');
        if (c < 0) continue;
        if (line.left(c).trimmed().compare(name, Qt::CaseInsensitive) == 0)
            return line.mid(c + 1).trimmed();
    }
    return QString();
}

// Extract a parameter (e.g. boundary, filename, name, charset) from a header
// value, handling quoted and unquoted forms. "" if absent.
// RFC 2047 encoded words ("=?utf-8?Q?...?=") appear wherever a header carries
// non-ASCII text — including an attachment's file name. Undecoded they reach
// the user as gibberish and, worse, become the name of a file written to disk.
// Adjacent encoded words are joined without the whitespace between them, as the
// standard requires.
static QString decodeEncodedWords(const QString &in)
{
    if (!in.contains(QStringLiteral("=?"))) return in;
    QString out;
    int pos = 0;
    bool lastWasWord = false;
    while (pos < in.length()) {
        const int start = in.indexOf(QStringLiteral("=?"), pos);
        if (start < 0) { out += in.mid(pos); break; }
        // charset ? encoding ? text ?=
        const int q1 = in.indexOf(QLatin1Char('?'), start + 2);
        const int q2 = q1 > 0 ? in.indexOf(QLatin1Char('?'), q1 + 1) : -1;
        const int end = q2 > 0 ? in.indexOf(QStringLiteral("?="), q2 + 1) : -1;
        if (q1 < 0 || q2 != q1 + 2 || end < 0) {          // not a well-formed word
            out += in.mid(pos, start - pos + 2);
            pos = start + 2;
            lastWasWord = false;
            continue;
        }
        const QString between = in.mid(pos, start - pos);
        // Whitespace BETWEEN two encoded words is separator, not content.
        if (!(lastWasWord && between.trimmed().isEmpty())) out += between;

        const QString charset = in.mid(start + 2, q1 - start - 2);
        const QChar enc = in.at(q1 + 1).toUpper();
        const QByteArray raw = in.mid(q2 + 1, end - q2 - 1).toLatin1();
        QByteArray bytes;
        if (enc == QLatin1Char('B')) {
            bytes = QByteArray::fromBase64(raw);
        } else if (enc == QLatin1Char('Q')) {
            for (int i = 0; i < raw.size(); ++i) {
                const char c = raw.at(i);
                if (c == '_') { bytes.append(' '); }
                else if (c == '=' && i + 2 < raw.size()) {
                    bool ok = false;
                    const int v = raw.mid(i + 1, 2).toInt(&ok, 16);
                    if (ok) { bytes.append(char(v)); i += 2; }
                    else bytes.append(c);
                } else bytes.append(c);
            }
        } else {
            out += in.mid(start, end + 2 - start);        // unknown encoding: verbatim
            pos = end + 2;
            lastWasWord = true;
            continue;
        }
        QTextCodec *codec = QTextCodec::codecForName(charset.toLatin1());
        out += codec ? codec->toUnicode(bytes) : QString::fromUtf8(bytes);
        pos = end + 2;
        lastWasWord = true;
    }
    return out;
}

static QString headerParam(const QString &unfolded, const QString &name, const QString &param)
{
    const QString val = headerValue(unfolded, name);
    if (val.isEmpty()) return QString();
    const QString needle = param.toLower() + QStringLiteral("=");
    const QString low = val.toLower();
    int p = low.indexOf(needle);
    if (p < 0) return QString();
    QString rest = val.mid(p + needle.length()).trimmed();
    if (rest.startsWith('"')) {
        int e = rest.indexOf('"', 1);
        return decodeEncodedWords(e > 0 ? rest.mid(1, e - 1) : rest.mid(1));
    }
    int e = rest.length();
    for (int k = 0; k < rest.length(); ++k)
        if (rest[k] == ';' || rest[k].isSpace()) { e = k; break; }
    return decodeEncodedWords(rest.left(e));
}

struct MimeAttachment {
    QString name;
    QString mimeType;
    QByteArray data;
    bool inlineImage = false;
};

// Size limits (anti memory-bomb DoS). A crafted message can't make us allocate
// unboundedly: oversized parts are skipped before decoding, and we stop once the
// running total / part count is reached. Tunable knobs — raise if you routinely
// receive bigger attachments.
static const qint64 kMaxPartBytes  = 64LL * 1024 * 1024;   // per part (encoded)
static const qint64 kMaxTotalBytes = 128LL * 1024 * 1024;  // all parts together
static const int    kMaxParts      = 256;                   // number of leaves
static const int    kMaxTextBytes  = 8 * 1024 * 1024;       // readable text body

struct MimeBudget { qint64 total = 0; int parts = 0; bool truncated = false; bool unlimited = false; };

// Recursively walk a MIME tree, collecting readable text and every leaf that is
// not inline body text (attachments, images). Best-effort, defensive on depth
// AND size (budget) so a malicious or huge message cannot exhaust memory.
static void walkMime(const QByteArray &mime, QString *textOut,
                     QList<MimeAttachment> *atts, int depth, MimeBudget *budget)
{
    if (depth > 12) return;
    if (!budget->unlimited && (budget->parts >= kMaxParts || budget->total >= kMaxTotalBytes)) {
        budget->truncated = true;
        return;
    }
    int sep = mime.indexOf("\r\n\r\n"); int seplen = 4;
    if (sep < 0) { sep = mime.indexOf("\n\n"); seplen = 2; }
    const QByteArray header = sep >= 0 ? mime.left(sep) : mime;
    const QByteArray body   = sep >= 0 ? mime.mid(sep + seplen) : QByteArray();

    const QString h = unfoldHeaders(header);
    const QString ctypeFull = headerValue(h, QStringLiteral("content-type"));
    const QString ctype = ctypeFull.section(';', 0, 0).trimmed().toLower();
    const QString cte = headerValue(h, QStringLiteral("content-transfer-encoding")).toLower();
    const QString cdisp = headerValue(h, QStringLiteral("content-disposition")).toLower();

    if (ctype.startsWith(QStringLiteral("multipart/"))) {
        QString bnd = headerParam(h, QStringLiteral("content-type"), QStringLiteral("boundary"));
        if (bnd.isEmpty()) return;
        const QByteArray delim = "--" + bnd.toUtf8();
        // Split the body into parts on lines that begin with the boundary.
        QList<QByteArray> chunks;
        QByteArray cur;
        bool started = false;
        for (const QByteArray &lineRaw : body.split('\n')) {
            QByteArray line = lineRaw;
            if (line.endsWith('\r')) line.chop(1);
            if (line.startsWith(delim)) {
                if (started && !cur.isEmpty()) chunks.append(cur);
                cur.clear();
                started = true;
                if (line == delim + "--") break;  // closing delimiter
                continue;
            }
            if (started) { cur.append(lineRaw); cur.append('\n'); }
        }
        const QString subtype = ctype.mid(QStringLiteral("multipart/").length());
        if (subtype == QStringLiteral("alternative")) {
            // Prefer the text/plain alternative; fall back to the first part.
            int chosen = -1;
            for (int i = 0; i < chunks.size(); ++i) {
                const QString ch = QString::fromUtf8(chunks[i].left(400)).toLower();
                if (ch.contains(QStringLiteral("text/plain"))) { chosen = i; break; }
            }
            if (chosen < 0 && !chunks.isEmpty()) chosen = 0;
            if (chosen >= 0) walkMime(chunks[chosen], textOut, atts, depth + 1, budget);
        } else {
            for (const QByteArray &ch : chunks) {
                if (!budget->unlimited && (budget->parts >= kMaxParts || budget->total >= kMaxTotalBytes)) {
                    budget->truncated = true;
                    break;
                }
                walkMime(ch, textOut, atts, depth + 1, budget);
            }
        }
        return;
    }

    // Leaf part. Guard on the ENCODED size BEFORE decoding, so an oversized part
    // never gets allocated/decoded at all (base64 decodes to ≤ the encoded size).
    if (!budget->unlimited && body.size() > kMaxPartBytes) { budget->truncated = true; return; }

    QByteArray decoded = body;
    if (cte.contains(QStringLiteral("quoted-printable"))) decoded = decodeQuotedPrintable(body);
    else if (cte.contains(QStringLiteral("base64")))      decoded = QByteArray::fromBase64(body);

    budget->parts += 1;
    budget->total += decoded.size();

    QString filename = headerParam(h, QStringLiteral("content-disposition"), QStringLiteral("filename"));
    if (filename.isEmpty())
        filename = headerParam(h, QStringLiteral("content-type"), QStringLiteral("name"));
    const bool isAttachment = cdisp.contains(QStringLiteral("attachment")) || !filename.isEmpty();

    if (!isAttachment && ctype == QStringLiteral("text/plain")) {
        if (budget->unlimited || textOut->size() < kMaxTextBytes) {
            if (!textOut->isEmpty()) textOut->append(QStringLiteral("\n"));
            textOut->append(QString::fromUtf8(decoded));
        } else budget->truncated = true;
    } else if (!isAttachment && ctype.isEmpty()) {
        // No content-type on a leaf: treat as plain text.
        if (budget->unlimited || textOut->size() < kMaxTextBytes) {
            if (!textOut->isEmpty()) textOut->append(QStringLiteral("\n"));
            textOut->append(QString::fromUtf8(decoded));
        } else budget->truncated = true;
    } else if (!isAttachment && ctype == QStringLiteral("text/html")) {
        // Keep HTML only if there was no plain alternative at all.
        if (textOut->isEmpty()) {
            QString s = QString::fromUtf8(decoded);
            s.remove(QRegExp(QStringLiteral("<[^>]*>")));
            textOut->append(s.trimmed());
        }
    } else {
        // Attachment / inline image / any non-text leaf.
        MimeAttachment a;
        a.mimeType = ctype.isEmpty() ? QStringLiteral("application/octet-stream") : ctype;
        a.name = filename;
        a.data = decoded;
        a.inlineImage = cdisp.contains(QStringLiteral("inline")) && a.mimeType.startsWith(QStringLiteral("image/"));
        atts->append(a);
    }
}

// The HTML body of a decrypted MIME entity: the first text/html leaf that is
// not an attachment, decoded per its transfer encoding and charset. walkMime
// keeps the plain alternative for reading; this is what the "simple HTML" view
// shows, so a decrypted mail gets the same choice as an unencrypted one.
static QString firstHtmlPart(const QByteArray &mime, int depth, bool unlimited)
{
    if (depth > 12) return QString();
    int sep = mime.indexOf("\r\n\r\n"); int seplen = 4;
    if (sep < 0) { sep = mime.indexOf("\n\n"); seplen = 2; }
    const QByteArray header = sep >= 0 ? mime.left(sep) : mime;
    const QByteArray body   = sep >= 0 ? mime.mid(sep + seplen) : QByteArray();
    const QString h = unfoldHeaders(header);
    const QString ctype = headerValue(h, QStringLiteral("content-type")).section(';', 0, 0).trimmed().toLower();

    if (ctype.startsWith(QStringLiteral("multipart/"))) {
        const QString bnd = headerParam(h, QStringLiteral("content-type"), QStringLiteral("boundary"));
        if (bnd.isEmpty()) return QString();
        const QByteArray delim = "--" + bnd.toUtf8();
        QByteArray cur;
        bool started = false;
        for (const QByteArray &lineRaw : body.split('\n')) {
            QByteArray line = lineRaw;
            if (line.endsWith('\r')) line.chop(1);
            if (line.startsWith(delim)) {
                if (started && !cur.isEmpty()) {
                    const QString found = firstHtmlPart(cur, depth + 1, unlimited);
                    if (!found.isEmpty()) return found;
                }
                cur.clear();
                started = true;
                if (line == delim + "--") break;
                continue;
            }
            if (started) { cur.append(lineRaw); cur.append('\n'); }
        }
        return QString();
    }

    if (ctype != QStringLiteral("text/html")) return QString();
    const QString cdisp = headerValue(h, QStringLiteral("content-disposition")).toLower();
    if (cdisp.contains(QStringLiteral("attachment"))) return QString();
    if (!unlimited && body.size() > kMaxTextBytes) return QString();
    const QString cte = headerValue(h, QStringLiteral("content-transfer-encoding")).toLower();
    QByteArray decoded = body;
    if (cte.contains(QStringLiteral("quoted-printable"))) decoded = decodeQuotedPrintable(body);
    else if (cte.contains(QStringLiteral("base64")))      decoded = QByteArray::fromBase64(body);
    const QByteArray charset = headerParam(h, QStringLiteral("content-type"), QStringLiteral("charset"))
                                   .trimmed().toLatin1();
    QTextCodec *codec = charset.isEmpty() ? nullptr : QTextCodec::codecForName(charset);
    return codec ? codec->toUnicode(decoded) : QString::fromUtf8(decoded);
}

// Sanitize a proposed attachment filename to a safe basename.
static QString safeName(const QString &name, int idx, const QString &mimeType)
{
    QString n = name;
    n.replace('/', '_').replace('\\', '_');
    n = n.section('/', -1);
    if (n.trimmed().isEmpty()) {
        QString ext = mimeType.section('/', 1, 1);
        if (ext.isEmpty()) ext = QStringLiteral("bin");
        n = QStringLiteral("attachment-%1.%2").arg(idx).arg(ext);
    }
    return n;
}

void GpgEngine::decryptMimeFile(const QString &pathOrUrl, const QString &passphrase)
{
    m_lastDecryptedHtml.clear();
    m_lastDecryptedOriginal.clear();
    QString path = pathOrUrl;
    if (path.startsWith(QStringLiteral("file://")))
        path = path.mid(7);

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        emit decryptMimeFinished(false, QString(), QString(), QVariantList(), QVariantMap(),
                                 QStringLiteral("Cannot open encrypted part"));
        return;
    }
    const QByteArray raw = f.readAll();
    f.close();

    // The part normally is the armored block itself; extract it defensively.
    int begin = raw.indexOf("-----BEGIN PGP MESSAGE-----");
    QByteArray block = (begin >= 0) ? raw.mid(begin) : raw;

    OnePassphraseProvider pp(passphrase);
    QGpgME::Protocol *pg = QGpgME::openpgp();
    std::unique_ptr<QGpgME::DecryptVerifyJob> job(pg ? pg->decryptVerifyJob(false) : nullptr);
    if (!job) {
        emit decryptMimeFinished(false, QString(), QString(), QVariantList(), QVariantMap(),
                                 QStringLiteral("GPGME context unavailable."));
        return;
    }
    configureJob(job.get(), &pp);
    // The decrypt succeeds when DECRYPTION worked; an embedded signature that
    // cannot be verified (signer's key missing) is not an error — it is
    // reported separately through the verification result / signature note.
    QByteArray out;
    const std::pair<GpgME::DecryptionResult, GpgME::VerificationResult> res =
        job->exec(block, out);
    // Asked counts, whatever the result says: the bundled gpgme does not put
    // the provider's cancel into the decryption result — the "decrypt" then
    // comes back clean with nothing in it.
    if (pp.needsPassphrase()) {
        emit decryptMimeFinished(false, QString(), QString(), QVariantList(), QVariantMap(),
                                 QString::fromLatin1(kNeedPassphrase));
        return;
    }
    if (res.first.error()) {
        qWarning() << "[gpg] decryptMime FAILED:" << gpgErrString(res.first.error());
        emit decryptMimeFinished(false, QString(), QString(), QVariantList(), QVariantMap(),
                                 friendlyGpgError(res.first.error()));
        return;
    }
    const QVariantMap sig = signatureInfo(res.second);
    const QString signedBy = signatureNote(sig);

    // Fully parse the inner MIME: body text + every attachment (size-bounded unless
    // the user just lifted the limit for this load).
    QString text;
    QList<MimeAttachment> atts;
    MimeBudget budget;
    budget.unlimited = sizeLimitLifted();

    // Protected headers of the ENCRYPTED entity, if it carries any (see
    // buildInnerMime). These are the recipients the sender put under the
    // encryption — for a blind copy the only place the open recipients appear.
    // Read from the top-level entity only, and only when it is marked as such.
    m_lastProtectedHeaders.clear();
    {
        int sep = out.indexOf("\r\n\r\n"); int seplen = 4;
        if (sep < 0) { sep = out.indexOf("\n\n"); seplen = 2; }
        Q_UNUSED(seplen)
        const QString h = unfoldHeaders(sep >= 0 ? out.left(sep) : out);
        if (headerValue(h, QStringLiteral("content-type")).contains(QLatin1String("protected-headers"),
                                                                   Qt::CaseInsensitive)) {
            static const char *kKeys[] = { "from", "to", "cc", "subject", "date" };
            for (const char *k : kKeys) {
                const QString v = headerValue(h, QString::fromLatin1(k)).trimmed();
                if (!v.isEmpty()) m_lastProtectedHeaders[QString::fromLatin1(k)] = v;
            }
        }
    }

    walkMime(out, &text, &atts, 0, &budget);
    m_lastDecryptedHtml = firstHtmlPart(out, 0, budget.unlimited);
    if (budget.truncated) {
        text.append(QStringLiteral("\n\n[Some content was skipped because it exceeded the size limit.]"));
        emit oversizedContent();   // let the UI offer a one-time "load without limit"
    }

    // Write decrypted attachments into a fresh private cache so QML can open
    // them. Cleared each time to avoid accumulating plaintext on disk.
    const QString cacheDir = decryptedCacheDir();
    QDir cd(cacheDir);
    if (cd.exists())
        for (const QString &old : cd.entryList(QDir::Files))
            cd.remove(old);
    QDir().mkpath(cacheDir);

    QVariantList attList;
    for (int i = 0; i < atts.size(); ++i) {
        const MimeAttachment &a = atts[i];
        const QString name = safeName(a.name, i, a.mimeType);
        // Two parts may carry the same file name; without a unique target the
        // second would silently replace the first and both list entries would
        // point at the same content.
        QString outPath = cacheDir + QStringLiteral("/") + name;
        if (QFileInfo::exists(outPath)) {
            QString stem = name, ext;
            const int dot = name.lastIndexOf(QLatin1Char('.'));
            if (dot > 0) { stem = name.left(dot); ext = name.mid(dot); }
            for (int n = 1; n < 1000; ++n) {
                outPath = cacheDir + QStringLiteral("/") + stem + QStringLiteral("-%1").arg(n) + ext;
                if (!QFileInfo::exists(outPath)) break;
            }
        }
        QFile af(outPath);
        bool written = false;
        if (af.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            af.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
            written = (af.write(a.data) == a.data.size()) && af.flush();
            af.close();
        }
        if (!written) { QFile::remove(outPath); continue; }
        QVariantMap m;
        m[QStringLiteral("name")] = QFileInfo(outPath).fileName();
        m[QStringLiteral("mimeType")] = a.mimeType;
        m[QStringLiteral("path")] = outPath;
        m[QStringLiteral("url")] = QStringLiteral("file://") + outPath;
        m[QStringLiteral("isImage")] = a.mimeType.startsWith(QStringLiteral("image/"));
        m[QStringLiteral("size")] = a.data.size();
        attList.append(m);
        qWarning() << "[mime] decrypted attachment" << name << a.mimeType << a.data.size() << "bytes";
    }

    // The decrypted entity itself, for "forward": it goes out unchanged.
    m_lastDecryptedOriginal = writeForwardFile(cacheDir, out);
    qWarning() << "[gpg] decrypted PGP/MIME:" << attList.size() << "attachment(s), signature"
               << (sig.value(QStringLiteral("status")).toString().isEmpty()
                   ? QStringLiteral("none") : sig.value(QStringLiteral("status")).toString());
    emit decryptMimeFinished(true, text.trimmed(), signedBy, attList, sig, QString());
}

QString GpgEngine::takeLastHtml()
{
    const QString h = m_lastDecryptedHtml;
    m_lastDecryptedHtml.clear();
    return h;
}

void GpgEngine::decryptText(const QString &armored, const QString &passphrase)
{
    const QByteArray in = armored.toUtf8();
    OnePassphraseProvider pp(passphrase);

    // The QML also routes CLEARSIGNED-only bodies here (with an empty
    // passphrase, "signature only") — those need verify, not decrypt.
    const bool clearsigned = in.contains("-----BEGIN PGP SIGNED MESSAGE-----");
    QByteArray out;
    GpgME::Error gerr;
    GpgME::VerificationResult vr;
    if (clearsigned) {
        QGpgME::Protocol *pg = QGpgME::openpgp();
        std::unique_ptr<QGpgME::VerifyOpaqueJob> job(pg ? pg->verifyOpaqueJob(false) : nullptr);
        if (!job) { emit decryptFinished(false, QString(), QString(), QStringLiteral("GPGME context unavailable."), QVariantMap()); return; }
        configureJob(job.get());
        vr = job->exec(in, out);
        gerr = vr.error();
    } else {
        QGpgME::Protocol *pg = QGpgME::openpgp();
        std::unique_ptr<QGpgME::DecryptVerifyJob> job(pg ? pg->decryptVerifyJob(false) : nullptr);
        if (!job) { emit decryptFinished(false, QString(), QString(), QStringLiteral("GPGME context unavailable."), QVariantMap()); return; }
        configureJob(job.get(), &pp);
        const std::pair<GpgME::DecryptionResult, GpgME::VerificationResult> res =
            job->exec(in, out);
        gerr = res.first.error();
        vr = res.second;
    }

    // Asked counts before the error code (see decryptMimeFile).
    if (pp.needsPassphrase()) {
        emit decryptFinished(false, QString(), QString(), QString::fromLatin1(kNeedPassphrase), QVariantMap());
    } else if (!gerr) {
        const QVariantMap sig = signatureInfo(vr);
        emit decryptFinished(true, QString::fromUtf8(out), signatureNote(sig), QString(), sig);
    } else {
        emit decryptFinished(false, QString(), QString(), friendlyGpgError(gerr), QVariantMap());
    }
}

// --- PGP/MIME sending via QMF ----------------------------------------------

// Normalize a UTF-8 text body to CRLF line endings (RFC 5322 / MIME).
static QByteArray toCrlf(const QByteArray &in)
{
    QByteArray b = in;
    b.replace("\r\n", "\n");
    b.replace('\n', "\r\n");
    return b;
}

// Assemble the inner MIME entity that will be encrypted as a whole: the body
// text plus every attachment. With no attachments it's a single text/plain
// entity; otherwise multipart/mixed.
// `protectedHeaders` are header lines placed INSIDE the entity that gets
// encrypted (draft-autocrypt-lamps-protected-headers, "memory hole"): From, To,
// Cc, Subject, Date. They travel under the encryption, so a blind copy can carry
// the open recipients without the outer headers — from which QMF derives the SMTP
// envelope — naming anyone. Recipients that implement the draft display them;
// the parameter protected-headers="v1" is what marks the entity, and clients
// that don't know it ignore the extra fields.
static QByteArray buildInnerMime(const QString &bodyText, const QVariantList &attachments, qint64 stamp,
                                 const QByteArray &protectedHeaders = QByteArray())
{
    const QByteArray CRLF = "\r\n";
    const QByteArray prot = protectedHeaders.isEmpty() ? QByteArray() : QByteArray("; protected-headers=\"v1\"");
    if (attachments.isEmpty()) {
        QByteArray m;
        m += "Content-Type: text/plain; charset=utf-8" + prot + CRLF;
        m += protectedHeaders;
        m += "Content-Transfer-Encoding: 8bit" + CRLF;
        m += CRLF;
        m += toCrlf(bodyText.toUtf8());
        if (!m.endsWith(CRLF)) m += CRLF;
        return m;
    }

    const QByteArray bnd = mimeBoundary();
    QByteArray m;
    m += "Content-Type: multipart/mixed; boundary=\"" + bnd + "\"" + prot + CRLF;
    m += protectedHeaders;
    m += "MIME-Version: 1.0" + CRLF;
    m += CRLF;

    // body text part
    m += "--" + bnd + CRLF;
    m += "Content-Type: text/plain; charset=utf-8" + CRLF;
    m += "Content-Transfer-Encoding: 8bit" + CRLF;
    m += CRLF;
    m += toCrlf(bodyText.toUtf8());
    if (!m.endsWith(CRLF)) m += CRLF;

    // attachment parts (base64, 76-char wrapped)
    for (const QVariant &v : attachments) {
        const QVariantMap a = v.toMap();
        QString path = a.value(QStringLiteral("path")).toString();
        if (path.isEmpty()) path = a.value(QStringLiteral("url")).toString();
        if (path.startsWith(QStringLiteral("file://"))) path = path.mid(7);
        if (a.value(QStringLiteral("entity")).toBool()) {
            // A forwarded original: carried as it is, not as a file attachment.
            if (!appendVerbatimEntity(&m, bnd, path))
                qWarning() << "[mime] send: cannot read forwarded message" << path;
            continue;
        }
        QFile af(path);
        if (!af.open(QIODevice::ReadOnly)) {
            qWarning() << "[mime] send: cannot read attachment" << path;
            continue;
        }
        const QByteArray data = af.readAll();
        af.close();
        QByteArray name = a.value(QStringLiteral("name")).toString().toUtf8();
        if (name.isEmpty()) name = QFileInfo(path).fileName().toUtf8();
        QByteArray mime = a.value(QStringLiteral("mimeType")).toString().toUtf8();
        name = mimeSafeName(name);           // see mimeheader.h
        mime = mimeSafeType(mime);

        m += "--" + bnd + CRLF;
        m += "Content-Type: " + mime + "; name=\"" + name + "\"" + CRLF;
        m += "Content-Transfer-Encoding: base64" + CRLF;
        m += "Content-Disposition: attachment; filename=\"" + name + "\"" + CRLF;
        m += CRLF;
        const QByteArray b64 = data.toBase64();
        for (int i = 0; i < b64.size(); i += 76) { m += b64.mid(i, 76); m += CRLF; }
    }
    m += "--" + bnd + "--" + CRLF;
    return m;
}

// --- Forwarding a message unchanged ----------------------------------------

// Quoted-printable for a part body the store keeps decoded (RFC 2045 6.7):
// lines stay lines, anything outside printable ASCII and a space or tab at
// the end of a line become =XX, long lines get soft breaks.
static QByteArray encodeQuotedPrintable(const QByteArray &in)
{
    QByteArray out;
    QByteArray text = in;
    text.replace("\r\n", "\n");
    const QList<QByteArray> lines = text.split('\n');
    static const char hex[] = "0123456789ABCDEF";
    for (int li = 0; li < lines.size(); ++li) {
        const QByteArray &line = lines.at(li);
        if (li == lines.size() - 1 && line.isEmpty()) break;   // trailing newline
        int col = 0;
        for (int i = 0; i < line.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(line.at(i));
            const bool last = (i == line.size() - 1);
            QByteArray piece;
            if ((c >= 33 && c <= 126 && c != '=') || ((c == ' ' || c == '\t') && !last))
                piece = QByteArray(1, char(c));
            else
                piece = QByteArray("=") + hex[c >> 4] + hex[c & 15];
            if (col + piece.size() > 75) { out += "=\r\n"; col = 0; }
            out += piece;
            col += piece.size();
        }
        out += "\r\n";
    }
    return out;
}

// Put a stored message back together as one MIME entity. The store keeps the
// header skeleton in one file and the bodies it fetched next to it, decoded,
// one file per part (see mimeLeavesPresent); a body found inline in the
// skeleton is still in its transfer encoding. Bodies from the side files are
// encoded again as their own header says, so the content is the sender's,
// byte for byte once decoded. The framework's internal marker fields are left
// out; at the top only the Content-* fields are kept — the envelope fields
// (From, Received, …) belong to the old delivery, not to the entity.
// Returns false while any part is missing or only partly here.
static bool rebuildStoredEntity(const QByteArray &mime, const QString &loc, const QString &partsDir,
                                int depth, QByteArray *out)
{
    if (depth > 12) return false;
    int sep = mime.indexOf("\r\n\r\n"); int seplen = 4;
    if (sep < 0) { sep = mime.indexOf("\n\n"); seplen = 2; }
    const QByteArray header = sep >= 0 ? mime.left(sep) : mime;
    const QByteArray body   = sep >= 0 ? mime.mid(sep + seplen) : QByteArray();

    const QString h = unfoldHeaders(header);
    if (!headerValue(h, QStringLiteral("x-qmf-internal-partial-content")).isEmpty()) return false;
    const QString ctype = headerValue(h, QStringLiteral("content-type"))
                          .section(';', 0, 0).trimmed().toLower();
    const QString cte = headerValue(h, QStringLiteral("content-transfer-encoding")).trimmed().toLower();

    // Header fields, each with its continuation lines.
    QByteArray hdrOut;
    QByteArray field;
    auto flush = [&]() {
        if (field.isEmpty()) return;
        const QByteArray name = field.left(field.indexOf(':')).trimmed().toLower();
        const bool keep = !name.startsWith("x-qmf-internal") && (depth > 0 || name.startsWith("content-"));
        if (keep) hdrOut += field + "\r\n";
        field.clear();
    };
    for (QByteArray line : header.split('\n')) {
        if (line.endsWith('\r')) line.chop(1);
        if (!line.isEmpty() && (line.at(0) == ' ' || line.at(0) == '\t')) {
            if (!field.isEmpty()) field += "\r\n" + line;
            continue;
        }
        flush();
        field = line;
    }
    flush();
    if (hdrOut.isEmpty()) hdrOut = "Content-Type: text/plain\r\n";

    if (ctype.startsWith(QStringLiteral("multipart/"))) {
        const QString bnd = headerParam(h, QStringLiteral("content-type"), QStringLiteral("boundary"));
        if (bnd.isEmpty()) return false;
        const QByteArray delim = "--" + bnd.toUtf8();
        QList<QByteArray> chunks;
        QByteArray cur;
        bool started = false;
        for (const QByteArray &lineRaw : body.split('\n')) {
            QByteArray line = lineRaw;
            if (line.endsWith('\r')) line.chop(1);
            if (line.startsWith(delim)) {
                if (started && !cur.isEmpty()) chunks.append(cur);
                cur.clear();
                started = true;
                if (line == delim + "--") break;
                continue;
            }
            if (started) { cur.append(lineRaw); cur.append('\n'); }
        }
        if (chunks.isEmpty()) return false;
        QByteArray m = hdrOut + "\r\n";
        for (int i = 0; i < chunks.size(); ++i) {
            const QString child = (loc.isEmpty() ? QString() : loc + QLatin1Char('.'))
                                  + QString::number(i + 1);
            QByteArray part;
            if (!rebuildStoredEntity(chunks.at(i), child, partsDir, depth + 1, &part)) return false;
            m += delim + "\r\n" + part;
        }
        m += delim + "--\r\n";
        *out = m;
        return true;
    }

    QByteArray encoded;
    QByteArray inl = body;
    while (inl.endsWith('\n') || inl.endsWith('\r')) inl.chop(1);
    if (!inl.trimmed().isEmpty()) {
        encoded = toCrlf(inl) + "\r\n";            // still in its transfer encoding
    } else {
        if (loc.isEmpty() || partsDir.isEmpty()) return false;
        QFile pf(partsDir + QLatin1Char('/') + loc);
        if (!pf.open(QIODevice::ReadOnly)) return false;
        const QByteArray data = pf.readAll();
        pf.close();
        if (data.isEmpty()) return false;
        if (cte.contains(QStringLiteral("base64"))) {
            const QByteArray b64 = data.toBase64();
            for (int i = 0; i < b64.size(); i += 76) encoded += b64.mid(i, 76) + "\r\n";
        } else if (cte.contains(QStringLiteral("quoted-printable"))) {
            encoded = encodeQuotedPrintable(data);
        } else {
            // The line break before the next boundary belongs to the boundary,
            // so the content's own last line break needs one more after it.
            encoded = toCrlf(data) + "\r\n";
        }
    }
    *out = hdrOut + "\r\n" + encoded;
    return true;
}

QString GpgEngine::stageOriginalForForward(int messageId)
{
    const QString path = messageFilePath(messageId);
    if (path.isEmpty()) return QString();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    const QByteArray raw = f.readAll();
    f.close();
    QByteArray entity;
    if (!rebuildStoredEntity(raw, QString(), path + QStringLiteral("-parts"), 0, &entity)) {
        qWarning() << "[fwd] message" << messageId << "is not complete on the device";
        return QString();
    }
    const QString out = writeForwardFile(decryptedCacheDir(), entity);
    qWarning() << "[fwd] staged message" << messageId << entity.size() << "bytes"
               << (out.isEmpty() ? "FAILED" : "");
    return out;
}

QString GpgEngine::takeLastOriginal()
{
    const QString p = m_lastDecryptedOriginal;
    m_lastDecryptedOriginal.clear();
    return p;
}

// --- Calendar invitations ---------------------------------------------------

static const int kMaxCalendarBytes = 4 * 1024 * 1024;

// The calendar part of a stored message: 0 = none, 1 = there is one but its
// content is not on the device, 2 = here, decoded to UTF-8 in *out. An
// invitation can be the whole message, one of the alternatives next to the
// text, or a file; the first two carry the method and win over a plain file.
// Works on the files for the same reasons as mimeLeavesPresent.
static int findCalendarPart(const QByteArray &mime, const QString &loc, const QString &partsDir,
                            int depth, bool filesToo, QByteArray *out)
{
    if (depth > 12) return 0;
    int sep = mime.indexOf("\r\n\r\n"); int seplen = 4;
    if (sep < 0) { sep = mime.indexOf("\n\n"); seplen = 2; }
    const QByteArray header = sep >= 0 ? mime.left(sep) : mime;
    const QByteArray body   = sep >= 0 ? mime.mid(sep + seplen) : QByteArray();
    const QString h = unfoldHeaders(header);
    const QString ctype = headerValue(h, QStringLiteral("content-type"))
                          .section(';', 0, 0).trimmed().toLower();

    if (ctype.startsWith(QStringLiteral("multipart/"))) {
        const QString bnd = headerParam(h, QStringLiteral("content-type"), QStringLiteral("boundary"));
        if (bnd.isEmpty()) return 0;
        const QByteArray delim = "--" + bnd.toUtf8();
        QByteArray cur;
        bool started = false;
        int index = 0, best = 0;
        for (const QByteArray &lineRaw : body.split('\n')) {
            QByteArray line = lineRaw;
            if (line.endsWith('\r')) line.chop(1);
            if (line.startsWith(delim)) {
                if (started && !cur.isEmpty()) {
                    ++index;
                    const QString child = (loc.isEmpty() ? QString() : loc + QLatin1Char('.'))
                                          + QString::number(index);
                    const int r = findCalendarPart(cur, child, partsDir, depth + 1, filesToo, out);
                    if (r == 2) return 2;
                    best = qMax(best, r);
                }
                cur.clear();
                started = true;
                if (line == delim + "--") break;
                continue;
            }
            if (started) { cur.append(lineRaw); cur.append('\n'); }
        }
        return best;
    }

    const bool inviting = ctype == QStringLiteral("text/calendar")
            && !headerParam(h, QStringLiteral("content-type"), QStringLiteral("method")).isEmpty();
    const bool file = ctype == QStringLiteral("text/calendar") || ctype == QStringLiteral("application/ics");
    if (!inviting && !(filesToo && file)) return 0;
    if (!headerValue(h, QStringLiteral("x-qmf-internal-partial-content")).isEmpty()) return 1;

    QByteArray data;
    if (!body.trimmed().isEmpty()) {
        if (body.size() > 2 * kMaxCalendarBytes) return 0;
        const QString cte = headerValue(h, QStringLiteral("content-transfer-encoding")).toLower();
        data = cte.contains(QStringLiteral("base64")) ? QByteArray::fromBase64(body)
             : cte.contains(QStringLiteral("quoted-printable")) ? decodeQuotedPrintable(body) : body;
    } else {
        // Beside the skeleton, where the store keeps bodies already decoded.
        if (loc.isEmpty() || partsDir.isEmpty()) return 1;
        QFile pf(partsDir + QLatin1Char('/') + loc);
        if (!pf.open(QIODevice::ReadOnly)) return 1;
        if (pf.size() > kMaxCalendarBytes) return 0;
        data = pf.readAll();
        if (data.isEmpty()) return 1;
    }
    const QByteArray charset = headerParam(h, QStringLiteral("content-type"), QStringLiteral("charset"))
                                   .trimmed().toLower().toLatin1();
    if (!charset.isEmpty() && charset != "utf-8" && charset != "us-ascii") {
        if (QTextCodec *codec = QTextCodec::codecForName(charset)) data = codec->toUnicode(data).toUtf8();
    }
    if (data.startsWith("\xEF\xBB\xBF")) data = data.mid(3);
    *out = data;
    return 2;
}

static int loadCalendarPart(int messageId, const QString &entityPath, QByteArray *ics)
{
    const QString path = entityPath.isEmpty() ? messageFilePath(messageId) : entityPath;
    if (path.isEmpty()) return 0;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > kSkeletonCeiling) return 0;
    const QByteArray raw = f.readAll();
    f.close();
    // Cheap test first: hardly any mail carries a calendar.
    const QByteArray low = raw.toLower();
    if (!low.contains("text/calendar") && !low.contains("application/ics")) return 0;
    const QString parts = entityPath.isEmpty() ? path + QStringLiteral("-parts") : QString();
    const int r = findCalendarPart(raw, QString(), parts, 0, false, ics);
    return r != 0 ? r : findCalendarPart(raw, QString(), parts, 0, true, ics);
}

// Which invitations were answered, so the page can say so after a restart. Only
// a hash of the event is kept, not what it was about.
static QString inviteAnswersPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/invite-answers.ini");
}
static QString inviteAnswerKey(const ICal::Calendar &cal)
{
    const ICal::Event *e = ICal::mainEvent(cal);
    if (!e) return QString();
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const char *n : { "UID", "RECURRENCE-ID", "SEQUENCE", "DTSTART" }) {
        const ICal::Line *l = e->find(n);
        hash.addData(l ? l->raw : QByteArray());
        hash.addData("\n", 1);
    }
    return QString::fromLatin1(hash.result().toHex());
}

QVariantMap GpgEngine::calendarInvite(int messageId, const QString &entityPath)
{
    QByteArray ics;
    const int state = loadCalendarPart(messageId, entityPath, &ics);
    if (state == 0) return QVariantMap();
    QVariantMap out;
    if (state == 2) {
        const ICal::Calendar cal = ICal::parse(ics);
        out = ICal::describe(cal);
        if (out.isEmpty()) {
            qWarning() << "[cal] message" << messageId << "calendar part not readable," << ics.size() << "bytes";
            return QVariantMap();
        }
        QSettings answers(inviteAnswersPath(), QSettings::IniFormat);
        out[QStringLiteral("answered")] = answers.value(inviteAnswerKey(cal)).toString();
    }
    out[QStringLiteral("present")] = (state == 2);
    qWarning() << "[cal] message" << messageId << "invitation, here:" << (state == 2)
               << "method:" << out.value(QStringLiteral("method")).toString();
    return out;
}

QString GpgEngine::exportInvite(int messageId, const QString &entityPath)
{
    QByteArray ics;
    if (loadCalendarPart(messageId, entityPath, &ics) != 2) return QString();
    const QString dir = decryptedCacheDir();
    QDir().mkpath(dir);
    QFile f(dir + QStringLiteral("/invitation-%1.ics").arg(messageId));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return QString();
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    const bool ok = f.write(ics) == ics.size() && f.flush();
    f.close();
    return ok ? f.fileName() : QString();
}

void GpgEngine::sendInviteReply(int messageId, const QString &entityPath,
                                int accountId, const QString &attendee,
                                const QString &fromAlias, const QString &partstat,
                                const QString &subject, const QString &bodyText, bool discreet)
{
    // Reported through the event loop, as every other send does, so the caller
    // is past its own dialog when the answer arrives.
    QTimer::singleShot(0, this, [=]() {
        QByteArray ics;
        ICal::Calendar cal;
        if (loadCalendarPart(messageId, entityPath, &ics) == 2) cal = ICal::parse(ics);
        const QString organizer = ICal::describe(cal).value(QStringLiteral("organizer")).toString();
        const QByteArray answer = ICal::reply(cal, attendee, partstat.toLatin1(), discreet,
                                              QDateTime::currentDateTimeUtc());
        if (organizer.isEmpty() || answer.isEmpty()) {
            emit sendFinished(false, QStringLiteral("The invitation names no organizer who could be answered."));
            return;
        }
        const QMailAccountId accId(static_cast<quint64>(accountId));
        const QString fromAddr = fromAlias.isEmpty()
                ? QMailAccount(accId).fromAddress().toString() : fromAlias;
        // The title is the stranger's text and ends up in a header.
        const QString subj = subject.simplified().remove(QRegularExpression(QStringLiteral("[\\x00-\\x1f\\x7f]")));
        const QByteArray bnd = mimeBoundary();
        QString domain = attendee.section('@', -1).trimmed();
        if (domain.isEmpty()) domain = QStringLiteral("localhost");

        QByteArray rfc;
        rfc += "From: " + fromAddr.toUtf8() + "\r\n";
        rfc += "To: " + organizer.toUtf8() + "\r\n";
        rfc += "Subject: " + subj.toUtf8() + "\r\n";
        rfc += "Date: " + QMailTimeStamp::currentDateTime().toString().toUtf8() + "\r\n";
        rfc += "Message-ID: <" + QByteArray::number(QDateTime::currentMSecsSinceEpoch())
             + "." + QByteArray::number(answer.size()) + "c@" + domain.toUtf8() + ">\r\n";
        rfc += "MIME-Version: 1.0\r\n";
        rfc += "Content-Type: multipart/alternative; boundary=\"" + bnd + "\"\r\n\r\n";
        rfc += "--" + bnd + "\r\nContent-Type: text/plain; charset=utf-8\r\n"
               "Content-Transfer-Encoding: 8bit\r\n\r\n" + toCrlf(bodyText.toUtf8()) + "\r\n";
        // The method in the header is what makes the other side's calendar act.
        rfc += "--" + bnd + "\r\nContent-Type: text/calendar; charset=utf-8; method=REPLY\r\n"
               "Content-Transfer-Encoding: base64\r\n\r\n";
        const QByteArray b64 = answer.toBase64();
        for (int i = 0; i < b64.size(); i += 76) rfc += b64.mid(i, 76) + "\r\n";
        rfc += "--" + bnd + "--\r\n";

        // Remembered only if the outbox took it; storeAndTransmit reports
        // through sendFinished, which is emitted before it returns.
        bool stored = false;
        const QMetaObject::Connection c = connect(this, &GpgEngine::sendFinished, this,
                                                  [&stored](bool ok) { stored = ok; }, Qt::DirectConnection);
        qWarning() << "[cal] answering message" << messageId << partstat << "account" << accountId;
        storeAndTransmit(accId, rfc, false);
        disconnect(c);
        if (stored) {
            QSettings answers(inviteAnswersPath(), QSettings::IniFormat);
            answers.setValue(inviteAnswerKey(cal), partstat);
        }
    });
}

// Unencrypted, unsigned send built here instead of by the system's composer
// path, for a message that carries a forwarded original: that one must go out
// as a part of its own, which the system path cannot express.
void GpgEngine::sendPlainMime(int accountId, const QString &subject,
                              const QStringList &to, const QStringList &cc,
                              const QStringList &bcc, const QString &bodyText,
                              const QVariantList &attachments, const QString &fromAlias)
{
    const qint64 stamp = QDateTime::currentMSecsSinceEpoch();
    const QByteArray inner = buildInnerMime(bodyText, attachments, stamp);
    const bool hasAtt = !attachments.isEmpty();
    QTimer::singleShot(0, this, [this, accountId, subject, to, cc, bcc, inner, hasAtt, fromAlias]() {
        const QMailAccountId accId(static_cast<quint64>(accountId));
        QMailAccount account(accId);
        const QString fromAddr = fromAlias.isEmpty() ? account.fromAddress().toString() : fromAlias;
        QByteArray rfc;
        rfc += "From: " + fromAddr.toUtf8() + "\r\n";
        rfc += "To: " + to.join(QStringLiteral(", ")).toUtf8() + "\r\n";
        if (!cc.isEmpty())  rfc += "Cc: " + cc.join(QStringLiteral(", ")).toUtf8() + "\r\n";
        if (!bcc.isEmpty()) rfc += "Bcc: " + bcc.join(QStringLiteral(", ")).toUtf8() + "\r\n";
        rfc += "Subject: " + subject.toUtf8() + "\r\n";
        rfc += "Date: " + QMailTimeStamp::currentDateTime().toString().toUtf8() + "\r\n";
        QString fromDomain = fromAddr.section('@', 1).trimmed();
        if (fromDomain.isEmpty()) fromDomain = QStringLiteral("localhost");
        rfc += "Message-ID: <" + QByteArray::number(QDateTime::currentMSecsSinceEpoch())
             + "." + QByteArray::number(inner.size()) + "p@" + fromDomain.toUtf8() + ">\r\n";
        // The multipart entity names its own MIME-Version; a single text part does not.
        if (!inner.contains("MIME-Version:")) rfc += "MIME-Version: 1.0\r\n";
        rfc += inner;
        qWarning() << "[fwd] plain send, account" << accountId << rfc.size() << "bytes";
        storeAndTransmit(accId, rfc, hasAtt);
    });
}

void GpgEngine::sendPgpMime(int accountId, const QString &subject,
                            const QStringList &to, const QStringList &cc,
                            const QVariantList &blindCopies, const QString &bodyText,
                            const QVariantList &attachments,
                            const QStringList &recipientFingerprints,
                            const QString &signFingerprint, const QString &passphrase,
                            const QString &fromAlias)
{
    const bool hasOpen = !to.isEmpty() || !cc.isEmpty();
    if (hasOpen && recipientFingerprints.isEmpty()) {
        emit sendFinished(false, QStringLiteral("No recipient key — cannot encrypt."));
        return;
    }
    if (!hasOpen && blindCopies.isEmpty()) {
        emit sendFinished(false, QStringLiteral("No recipient — nothing to send."));
        return;
    }

    // 1. Inner MIME entity, built ONCE — every copy carries the same content.
    //    Its protected headers name the OPEN audience (To/Cc) in every copy, so a
    //    blind recipient still learns whom the message went to, the way they would
    //    with a classic single-message Bcc — while the open recipients' copies say
    //    nothing they don't already know. Only the sender's own address and the
    //    open recipients ever appear here; a blind address never does.
    const QMailAccountId accIdForHdrs(static_cast<quint64>(accountId));
    // The sender may have picked one of the account's alias addresses; that
    // choice must show in the protected headers too, or the signed part would
    // name a different sender than the envelope does.
    const QString fromAddr = fromAlias.isEmpty()
            ? QMailAccount(accIdForHdrs).fromAddress().toString() : fromAlias;
    QByteArray prot;
    if (!fromAddr.isEmpty()) prot += "From: " + fromAddr.toUtf8() + "\r\n";
    if (!to.isEmpty())       prot += "To: " + to.join(QStringLiteral(", ")).toUtf8() + "\r\n";
    if (!cc.isEmpty())       prot += "Cc: " + cc.join(QStringLiteral(", ")).toUtf8() + "\r\n";
    if (!subject.isEmpty())  prot += "Subject: " + subject.toUtf8() + "\r\n";
    prot += "Date: " + QMailTimeStamp::currentDateTime().toString().toUtf8() + "\r\n";

    const qint64 stamp = QDateTime::currentMSecsSinceEpoch();
    const QByteArray inner = buildInnerMime(bodyText, attachments, stamp, prot);

    // 2. Encrypt it once per audience. Everyone named in one ciphertext can be
    //    read off it (one PKESK packet per recipient key, key id in the clear),
    //    so a blind copy only stays blind in a message of its own.
    QVariantList copies;
    QString err;
    if (hasOpen) {
        QByteArray cipher;
        if (!encryptRaw(recipientFingerprints, inner, signFingerprint, passphrase, &cipher, &err)) {
            emit sendFinished(false, err);
            return;
        }
        QVariantMap c;
        c[QStringLiteral("to")] = to;
        c[QStringLiteral("cc")] = cc;
        c[QStringLiteral("bcc")] = QStringList();   // never a Bcc header here
        c[QStringLiteral("cipher")] = cipher;
        copies.append(c);
    }
    for (const QVariant &bv : blindCopies) {
        const QVariantMap b = bv.toMap();
        const QString addr = b.value(QStringLiteral("address")).toString().trimmed();
        const QStringList fprs = b.value(QStringLiteral("fprs")).toStringList();
        if (addr.isEmpty() || fprs.isEmpty()) {
            emit sendFinished(false, QStringLiteral("No key for blind copy recipient %1.").arg(addr));
            return;
        }
        QByteArray cipher;
        if (!encryptRaw(fprs, inner, signFingerprint, passphrase, &cipher, &err)) {
            emit sendFinished(false, err);
            return;
        }
        QVariantMap c;
        // The blind copy is addressed TO its own recipient, and carries neither the
        // open recipients (QMF builds the SMTP envelope from these headers — a real
        // To: would deliver this copy to them a second time) nor a Bcc header.
        // MEASURED, do not "fix" back: the conventional placeholder
        // "To: undisclosed-recipients:;" got the message refused outright by the
        // sending provider — 554 5.7.1 Spam message rejected, while the open copy
        // of the very same send was accepted (14.08.2026, msg 12899). An opaque
        // encrypted body plus a recipient-less To is a spam signature; addressing
        // the recipient by name is what every other client does anyway.
        c[QStringLiteral("to")] = QStringList(addr);
        c[QStringLiteral("cc")] = QStringList();
        c[QStringLiteral("bcc")] = QStringList();
        c[QStringLiteral("cipher")] = cipher;
        copies.append(c);
    }

    // 3. Build + store + transmit the message — but DEFERRED off the current
    //    call stack. sendPgpMime is invoked synchronously from QML, typically
    //    from the PassphraseDialog's `accepted` handler while a page transition
    //    is still animating. Doing the QMF work (QMailMessage construction,
    //    QMailStore::addMessage, transmit) right here, on the GUI thread, in the
    //    middle of that transition deadlocks the render/compositor → the app
    //    freezes ~95 s and lipstick kills it. Same render-freeze class as the
    //    QMailMessage-in-plugin header bug and the BusyIndicator bug.
    //    Posting it via a 0-timer lets the QML call return, the page transition
    //    finish and the engine render one clean frame; THEN the QMF work runs on
    //    an idle GUI-thread turn. Capture everything by value.
    qWarning() << "[send] encrypted ok (" << copies.size() << "message(s), "
               << blindCopies.size() << "blind); deferring QMF build, accountId=" << accountId;
    QTimer::singleShot(0, this, [this, accountId, subject, copies, attachments, fromAlias]() {
        finishPgpMimeSend(accountId, subject, copies, !attachments.isEmpty(), fromAlias);
    });
}

// Runs on a fresh, idle GUI-thread turn (posted from sendPgpMime). Builds the
// outer multipart/encrypted (RFC 3156) message, stores it in the outbox and
// kicks off transmission. Must NOT run inline during a page transition.
void GpgEngine::finishPgpMimeSend(int accountId, const QString &subject,
                                  const QVariantList &copies, bool hasAttachments,
                                  const QString &fromAlias)
{
    const QMailAccountId accId(static_cast<quint64>(accountId));
    QMailAccount account(accId);
    const QString fromAddr = fromAlias.isEmpty() ? account.fromAddress().toString() : fromAlias;
    qWarning() << "[send] building" << copies.size() << "message(s), account"
               << accountId << "from" << fromAddr;

    // One message per audience (see sendPgpMime). Each is stored on its own;
    // the transmit at the end pushes the whole outbox in one go.
    QList<quint64> storedCopies;           // this send's copies, for a rollback
    for (int ci = 0; ci < copies.size(); ++ci) {
        const QVariantMap copy = copies.at(ci).toMap();
        const QStringList to    = copy.value(QStringLiteral("to")).toStringList();
        const QStringList cc    = copy.value(QStringLiteral("cc")).toStringList();
        const QStringList bcc   = copy.value(QStringLiteral("bcc")).toStringList();
        const QByteArray cipher = copy.value(QStringLiteral("cipher")).toByteArray();

        // Build the ENTIRE outer multipart/encrypted (RFC 3156) message as raw
        // RFC 2822 bytes and parse it in ONE shot via fromRfc2822(). This avoids the
        // incremental content-mutating QMF calls (setMessageType/setMultipartType/
        // QMailMessagePart::fromData/appendPart) — one of which blocks the GUI thread
        // forever on this device (confirmed: the first such call, setMessageType,
        // never returns → Wayland freeze → app killed). fromRfc2822 parses content
        // through a different code path; afterwards we only touch metadata.
        const QByteArray boundary = mimeBoundary();
        QByteArray rfc;
        rfc += "From: " + fromAddr.toUtf8() + "\r\n";
        // Defensive: a message with no To at all scores with spam filters. Blind
        // copies are addressed to their own recipient (see sendPgpMime), so this
        // placeholder is not normally reached.
        if (to.isEmpty() && cc.isEmpty())
            rfc += "To: undisclosed-recipients:;\r\n";
        else
            rfc += "To: " + to.join(QStringLiteral(", ")).toUtf8() + "\r\n";
        if (!cc.isEmpty())  rfc += "Cc: " + cc.join(QStringLiteral(", ")).toUtf8() + "\r\n";
        if (!bcc.isEmpty()) rfc += "Bcc: " + bcc.join(QStringLiteral(", ")).toUtf8() + "\r\n";
        // The real subject travels INSIDE the encryption (protected headers, see
        // buildInnerMime); outside stands the placeholder other clients use too.
        // Otherwise the one header that often says more than the body would ride
        // in the clear past every server on the way. Only the encrypted path does
        // this — a signed-only message hides nothing from someone who can read the
        // body anyway. Clients without protected-header support show "..."; that is
        // the price, and the reason this is worth a second look before release.
        rfc += "Subject: ...\r\n";
        rfc += "Date: " + QMailTimeStamp::currentDateTime().toString().toUtf8() + "\r\n";
        // Message-ID: a bare, header-sparse mail scores higher with spam filters, so
        // give it the standard headers a normal client emits. Domain from the sender;
        // uniqueness from the timestamp + ciphertext size (no RNG needed).
        QString fromDomain = fromAddr.section('@', 1).trimmed();
        if (fromDomain.isEmpty()) fromDomain = QStringLiteral("localhost");
        // The copy index keeps the copies of ONE send apart: they are built in the
        // same millisecond, and two audiences can produce equally sized ciphertext.
        // Duplicate Message-IDs invite servers to treat the copies as one mail.
        rfc += "Message-ID: <" + QByteArray::number(QDateTime::currentMSecsSinceEpoch())
             + "." + QByteArray::number(cipher.size()) + "." + QByteArray::number(ci)
             + "@" + fromDomain.toUtf8() + ">\r\n";
        // No User-Agent: it is optional, and "harbour-sfmail" is a token no filter has
        // ever seen, which makes every message from this app individually identifiable
        // to content scoring. Dropped while chasing a provider-side 554 that hit only
        // this client while other clients on the same account went through.
        rfc += "MIME-Version: 1.0\r\n";
        rfc += "Content-Type: multipart/encrypted; protocol=\"application/pgp-encrypted\";\r\n";
        rfc += " boundary=\"" + boundary + "\"\r\n";
        rfc += "\r\n";
        rfc += "This is an OpenPGP/MIME encrypted message (RFC 3156).\r\n\r\n";
        rfc += "--" + boundary + "\r\n";
        rfc += "Content-Type: application/pgp-encrypted\r\n";
        rfc += "Content-Description: PGP/MIME version identification\r\n\r\n";
        rfc += "Version: 1\r\n\r\n";
        rfc += "--" + boundary + "\r\n";
        // No name/filename on the ciphertext part. QMF re-derives a part's Content-Type
        // when fromRfc2822() parses our bytes, and it does so from the FILE EXTENSION:
        // ".asc" became application/pgp-signature on SFOS 4.6 (libqmfclient git144) and
        // text/plain; charset=utf-8 on 5.1 (git185) — same package, two devices, measured.
        // The text/plain variant makes a multipart/encrypted whose ciphertext claims to
        // be text, which content filters score as an obfuscated payload: the provider
        // answered 554 for the 5.1 device while the identical mail from 4.6 arrived with
        // a negative spam score. Without a name there is no extension to sniff, and the
        // declared application/octet-stream (RFC 3156) has a chance to survive. Correcting
        // it afterwards through QMF's own API is NOT an option — partAt() detaches the
        // private impl and crashes in the ABI shim (tried, reproducible, see
        // qmf_abi_compat.cpp). Neither name nor filename is required by RFC 3156.
        rfc += "Content-Type: application/octet-stream\r\n";
        rfc += "Content-Description: OpenPGP encrypted message\r\n";
        rfc += "Content-Disposition: inline\r\n\r\n";
        // gpg --armor emits LF-only line endings. Embedding it verbatim leaves bare
        // <LF> bytes in the part body; strict SMTP servers (Postfix >=3.9 rejects
        // bare LF by default since 2024, anti-SMTP-smuggling) reject the whole message
        // with "521 5.5.2 … bare <LF> received" — and the bad bytes are stored, so
        // even the native client can't send it. Normalize the ciphertext to CRLF.
        const QByteArray cipherCrlf = toCrlf(cipher);
        rfc += cipherCrlf;
        if (!cipherCrlf.endsWith("\r\n")) rfc += "\r\n";
        rfc += "--" + boundary + "--\r\n";


        quint64 stored = 0;
        if (!storeInOutbox(accId, rfc, hasAttachments, &stored)) {
            withdrawFromOutbox(storedCopies);
            emit sendFinished(false, QStringLiteral("Could not store the message in the outbox."));
            return;
        }
        storedCopies << stored;
    }

    // Safely queued. Report success now, do NOT wait for the transmit callback
    // (it fires unreliably in this sandbox — see storeAndTransmit).
    emit sendFinished(true, QString());
    transmitOutbox(accId);
}

// Shared tail for both PGP/MIME paths (encrypted + signed). Parse the fully-built
// RFC2822 bytes in ONE shot (fromRfc2822 — the incremental QMF setters block the
// GUI thread on this device), store in the account's outbox and transmit. QMF
// transmits the stored content VERBATIM (proven by the bare-LF bug reaching SMTP),
// so a detached signature over the exact bytes we store survives transmission.
void GpgEngine::storeAndTransmit(const QMailAccountId &accId, const QByteArray &rfc,
                                 bool hasAttachments)
{
    QMailAccount account(accId);
    // Heap-allocate and INTENTIONALLY never delete this message. Destroying a
    // QMailMessage built here via fromRfc2822 intermittently crashes (SIGSEGV) in
    // the QMF ABI-shim destructor ~immediately after addMessage/transmit — a
    // confirmed use-after-free of the message's private impl (core dump: crash in
    // ~QPrivateImplementationPointer<QMailMessageMetaDataPrivate>, calling a
    // garbage delete_function). The device's libQmfClient does not export the
    // template destructors, so we can't fix it in the shim; the same shim is fine
    // for QMailMessageMetaData(id) loaded elsewhere, so the problem is specific to
    // the store/transmit lifecycle of THIS object. Sends are infrequent, so leaking
    // one small QMailMessage per send is the safe trade-off (no destructor → no
    // UAF). C++17 guaranteed elision means no temporary is created/destroyed here.
    QMailMessage *msg = new QMailMessage(QMailMessage::fromRfc2822(rfc));

    msg->setParentAccountId(accId);
    // The sending account may have NO standard Outbox folder (e.g. an account that
    // only has Junk/Drafts/Sent/Trash/Inbox). QMF then rejects addMessage with
    // "Invalid parent folder id". Fall back to the shared local-storage folder
    // (id 1) — the QMF outbox the messageserver uses for outgoing mail. Build that
    // id NUMERICALLY: the QMailFolder::LocalStorageFolderId (PredefinedFolderId)
    // ctor tries to (re)create/resolve the folder via the messageserver and BLOCKS
    // the GUI thread forever on this device. Folder 1 already exists.
    QMailFolderId outbox = account.standardFolder(QMailFolder::OutboxFolder);
    if (!outbox.isValid()) outbox = QMailFolderId(static_cast<quint64>(1));
    msg->setParentFolderId(outbox);

    msg->setStatus(QMailMessage::Outgoing, true);
    msg->setStatus(QMailMessage::ContentAvailable, true);
    msg->setStatus(QMailMessage::Read, true);
    msg->setStatus(QMailMessage::Outbox, true);
    msg->setStatus(QMailMessage::HasAttachments, hasAttachments);

    qWarning() << "[send] parts built, calling addMessage…";
    if (!QMailStore::instance()->addMessage(msg)) {
        emit sendFinished(false, QStringLiteral("Could not store the message in the outbox."));
        return;
    }
    m_outboxSeen.insert(msg->id().toULongLong());
    qWarning() << "[send] stored msg" << msg->id().toULongLong() << "in outbox — queued";

    // The message is now safely in the outbox. Report success IMMEDIATELY so the
    // composer closes — do NOT wait for the transmit callback. That callback
    // (QMailTransmitAction::activityChanged) fires unreliably in this sandbox, so
    // waiting leaves the composer stuck on "sending…" (looks like a freeze) even
    // though the messageserver delivers the outbox message just fine (confirmed
    // via SMTP). Fire-and-forget outbox semantics, like a normal mail client.
    emit sendFinished(true, QString());
    transmitOutbox(accId);
}

// The store half on its own, so a send with blind copies can queue several
// messages before transmitting (one message per audience — see sendPgpMime).
// Returns false if the store rejected it; the caller reports the failure.
// A send with blind copies stores one message per audience. When a later copy
// cannot be stored, the earlier ones must not stay behind: the user is told the
// send failed and sends again, while the next transmit would push the leftovers
// out — a double delivery, or a blind copy nobody meant to send any more.
void GpgEngine::withdrawFromOutbox(const QList<quint64> &ids)
{
    if (ids.isEmpty()) return;
    QMailMessageIdList list;
    for (quint64 id : ids) {
        list << QMailMessageId(id);
        noteOwnDelete(int(id));
    }
    QMailStore::instance()->removeMessages(QMailMessageKey::id(list), QMailStore::NoRemovalRecord);
    qWarning() << "[send] took back" << ids.size() << "stored cop(y/ies) of a failed send";
    emit outboxChanged();
}

bool GpgEngine::storeInOutbox(const QMailAccountId &accId, const QByteArray &rfc,
                              bool hasAttachments, quint64 *storedId)
{
    QMailAccount account(accId);
    // Heap-allocated and never deleted, exactly as in storeAndTransmit above —
    // destroying a fromRfc2822-built QMailMessage crashes in the QMF ABI shim.
    QMailMessage *msg = new QMailMessage(QMailMessage::fromRfc2822(rfc));
    msg->setParentAccountId(accId);
    QMailFolderId outbox = account.standardFolder(QMailFolder::OutboxFolder);
    if (!outbox.isValid()) outbox = QMailFolderId(static_cast<quint64>(1));
    msg->setParentFolderId(outbox);
    msg->setStatus(QMailMessage::Outgoing, true);
    msg->setStatus(QMailMessage::ContentAvailable, true);
    msg->setStatus(QMailMessage::Read, true);
    msg->setStatus(QMailMessage::Outbox, true);
    msg->setStatus(QMailMessage::HasAttachments, hasAttachments);
    if (!QMailStore::instance()->addMessage(msg)) {
        qWarning() << "[send] addMessage FAILED";
        return false;
    }
    m_outboxSeen.insert(msg->id().toULongLong());
    if (storedId) *storedId = msg->id().toULongLong();
    qWarning() << "[send] stored msg" << msg->id().toULongLong() << "in outbox — queued";
    return true;
}

// The transmit half. QMF has no per-message send: this pushes the account's
// whole outbox, which is why several stored copies need only ONE call.
// One transmit action for the whole app — the S/MIME engine hands its outboxes
// over too (see instance()). A QMF action runs one request at a time: a second
// transmitMessages() while the first is still out is refused ("Unable to
// allocate new action"), and that account was then never actually retried. So
// accounts queue here and go out one after the other.
QMailTransmitAction *GpgEngine::transmitAction()
{
    if (!m_tx) {
        m_tx = new QMailTransmitAction(this);
        // A request that never reports back must not hold the queue for good.
        m_txTimeout.setSingleShot(true);
        m_txTimeout.setInterval(5 * 60 * 1000);
        connect(&m_txTimeout, &QTimer::timeout, this, [this]() {
            qWarning() << "[send] no sign of life for account" << m_txCurrent
                       << "in 5 minutes - giving up on this attempt";
            const quint64 acc = m_txCurrent;
            m_tx->cancelOperation();
            m_txCurrent = 0;
            scheduleRetry(acc);
            // Let the cancelled request's own answer arrive (and be ignored,
            // see below) before the next one starts.
            QTimer::singleShot(2000, this, [this]() { pumpTransmit(); });
        });
        // The limit counts from the last sign of life, not from the start: a
        // large message over a slow link reports progress and must not be
        // cut off half-way (cancelling aborts the SMTP transfer).
        connect(m_tx, &QMailServiceAction::progressChanged, this, [this](uint, uint) {
            if (m_txCurrent) m_txTimeout.start();
        });
        connect(m_tx, &QMailTransmitAction::activityChanged, this,
                [this](QMailServiceAction::Activity a) {
            if (a != QMailServiceAction::Successful && a != QMailServiceAction::Failed) {
                if (m_txCurrent) m_txTimeout.start();
                return;
            }
            if (!m_txCurrent) return;          // answer to an attempt given up on
            m_txTimeout.stop();
            const quint64 acc = m_txCurrent;
            m_txCurrent = 0;
            if (a == QMailServiceAction::Successful) {
                qWarning() << "[send] transmit Successful, account" << acc;
                m_credBlocked.remove(acc);
                m_retryStepOf.remove(acc);
                m_retryDueAt.remove(acc);
                m_retryGivenUp.remove(acc);
                armRetryTimer();
                emit outboxChanged();
                // "" = nothing waits any more: the UI clears its notice.
                if (outboxTotal() == 0) emit retryStopped(QString());
            } else {
                qWarning() << "[send] transmit Failed, account" << acc << ":" << m_tx->status().text;
                onTransmitFailed(acc, m_tx->status().text, m_tx->status().errorCode);
            }
            QTimer::singleShot(0, this, [this]() { pumpTransmit(); });
        });
    }
    return m_tx;
}

GpgEngine *GpgEngine::s_instance = nullptr;

GpgEngine *GpgEngine::instance()
{
    return s_instance;
}

void GpgEngine::transmitOutbox(const QMailAccountId &accId)
{
    // Queue the account's outbox for transmission (messageserver does the
    // actual SMTP).
    const quint64 acc = accId.toULongLong();
    if (!acc) return;
    rememberOutboxAccount(acc);
    // Also when this account is being sent right now: that request took its
    // outbox as it was, and a message stored meanwhile needs one more.
    if (!m_txQueue.contains(acc)) m_txQueue << acc;
    pumpTransmit();
    emit outboxChanged();
}

void GpgEngine::pumpTransmit()
{
    if (m_txCurrent || m_txQueue.isEmpty()) return;
    m_txCurrent = m_txQueue.takeFirst();
    const QMailAccountId accId(m_txCurrent);
    qWarning() << "[send] transmitting outbox of account" << m_txCurrent
               << "holding" << outboxCount(int(m_txCurrent));
    QMailTransmitAction *tx = transmitAction();
    m_txTimeout.start();
    tx->transmitMessages(accId);
}

// Accounts whose outbox we are trying to flush. Kept as a set: with two accounts
// the single "last account" the retry used to remember meant the other one's
// mail was never sent again.
void GpgEngine::rememberOutboxAccount(quint64 acc)
{
    if (acc && !m_retryAccounts.contains(acc)) m_retryAccounts.insert(acc);
}

// --- Re-sending a stuck outbox ---------------------------------------------
//
// QMF has no per-message send: QMailTransmitAction::transmitMessages(account)
// pushes that account's whole outbox. There was no way to retry at all before —
// the app's "Sync" only ever RETRIEVES (retrieveMessageList / synchronizeInbox),
// so a message that failed once sat there until the next new mail happened to
// flush the outbox along with it.

// Minutes between automatic attempts. Deliberately finite: a server that refuses
// a message for good (5xx) will refuse it forever, and hammering it only damages
// the sender's reputation.
static const int kRetryMinutes[] = { 1, 2, 5, 10, 15, 30, 45, 60 };
static const int kRetryCount = int(sizeof(kRetryMinutes) / sizeof(kRetryMinutes[0]));

// A permanent refusal is not worth repeating: the server judged the message,
// not the connection. QMF classifies the failure itself — that is the reliable
// signal; the 5xx text is only a fallback for codes QMF maps to a generic
// error. (Reading the free-text alone used to misfire on any message that
// merely mentioned a three-digit number in the server's reply.)
static bool isPermanentFailure(const QString &err, int code)
{
    switch (code) {
    case QMailServiceAction::Status::ErrInvalidAddress:
    case QMailServiceAction::Status::ErrInvalidData:
    case QMailServiceAction::Status::ErrConfiguration:
    case QMailServiceAction::Status::ErrLoginFailed:
    case QMailServiceAction::Status::ErrNonexistentMessage:
        return true;
    case QMailServiceAction::Status::ErrNoConnection:
    case QMailServiceAction::Status::ErrConnectionNotReady:
    case QMailServiceAction::Status::ErrConnectionInUse:
    case QMailServiceAction::Status::ErrTimeout:
    case QMailServiceAction::Status::ErrInternalStateReset:
        return false;                       // transient: keep trying
    default:
        break;
    }
    static const QRegularExpression re(QStringLiteral("\\b5[0-9][0-9]\\b"));
    return re.match(err).hasMatch();
}

// The system refused the account's sign-in for outgoing mail. QMF reports some
// of these as a login failure and others — the single sign-on service's
// refusals — only through their text.
static bool isCredentialFailure(const QString &err, int code)
{
    if (code == QMailServiceAction::Status::ErrLoginFailed) return true;
    return err.contains(QLatin1String("SSO error"), Qt::CaseInsensitive)
        || err.contains(QLatin1String("Unable to use account"), Qt::CaseInsensitive)
        || err.contains(QLatin1String("credential"), Qt::CaseInsensitive);
}

int GpgEngine::outboxCount(int accountId)
{
    QMailAccountId accId(static_cast<quint64>(accountId));
    if (!accId.isValid()) return 0;
    QMailMessageKey key(QMailMessageKey::parentAccountId(accId));
    key &= QMailMessageKey::status(QMailMessage::Outbox, QMailDataComparator::Includes);
    return QMailStore::instance()->countMessages(key);
}

// Remember every message currently in an outbox. Only ever adds: a message
// may lose its outbox flag a moment before it is removed.
void GpgEngine::refreshOutboxSeen()
{
    QMailStore *st = QMailStore::instance();
    if (!st) return;
    const QMailMessageKey key(QMailMessageKey::status(QMailMessage::Outbox,
                                                      QMailDataComparator::Includes));
    for (const QMailMessageId &id : st->queryMessages(key))
        m_outboxSeen.insert(id.toULongLong());
}

// How many messages are waiting in ANY account's outbox, and for which accounts.
// A message that could not be sent is invisible in this app unless something
// says so on a page the user actually looks at — offline, the composer closes
// and the mail simply stays put.
int GpgEngine::outboxTotal()
{
    QMailMessageKey key(QMailMessageKey::status(QMailMessage::Outbox, QMailDataComparator::Includes));
    QMailStore *st = QMailStore::instance();
    return st ? st->countMessages(key) : 0;
}

QVariantList GpgEngine::outboxAccounts()
{
    QVariantList res;
    QMailStore *st = QMailStore::instance();
    if (!st) return res;
    QMailMessageKey key(QMailMessageKey::status(QMailMessage::Outbox, QMailDataComparator::Includes));
    QSet<quint64> seen;
    for (const QMailMessageId &id : st->queryMessages(key)) {
        const QMailMessageMetaData meta(id);
        const quint64 acc = meta.parentAccountId().toULongLong();
        if (!acc || seen.contains(acc)) continue;
        seen.insert(acc);
        QVariantMap m;
        m[QStringLiteral("accountId")] = QVariant::fromValue(int(acc));
        m[QStringLiteral("name")] = QMailAccount(meta.parentAccountId()).name();
        res.append(m);
    }
    return res;
}

// Try every account that still has something in its outbox. This is the
// user's tap: accounts whose sign-in was refused get another chance, since
// the user may just have fixed it.
void GpgEngine::retryAllOutboxes()
{
    // The user's tap: every account gets a fresh start, including those whose
    // sign-in was refused or whose schedule ran out — the cause may be fixed.
    m_credBlocked.clear();
    m_retryGivenUp.clear();
    m_retryStepOf.clear();
    m_retryDueAt.clear();
    armRetryTimer();
    for (const QVariant &v : outboxAccounts()) {
        const int acc = v.toMap().value(QStringLiteral("accountId")).toInt();
        rememberOutboxAccount(quint64(acc));
        retryOutbox(acc);
    }
}

// The schedule is kept PER ACCOUNT: one step counter and one due time each,
// and one timer that wakes for whichever account is due first. A single
// counter for all accounts counted twice with two failing accounts, and one
// account's permanent refusal stopped another account's retries.
//
// Accounts are left out while their sign-in is refused (each attempt only
// flags the account "needs update" in the system again — right after the user
// entered the password, and on every start of the app) and once their
// schedule is used up or the server refused the message for good.
void GpgEngine::retryOutboxesAutomatically()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QList<quint64> accs = m_retryDueAt.keys();
    for (quint64 acc : accs) {
        if (m_retryDueAt.value(acc) > now) continue;
        m_retryDueAt.remove(acc);
        if (m_credBlocked.contains(acc) || m_retryGivenUp.contains(acc)) continue;
        if (outboxCount(int(acc)) == 0) { m_retryStepOf.remove(acc); continue; }
        qWarning() << "[send] automatic retry" << m_retryStepOf.value(acc)
                   << "of" << kRetryCount << "for account" << acc;
        retryOutbox(int(acc));
    }
    armRetryTimer();
}

void GpgEngine::armRetryTimer()
{
    qint64 next = 0;
    for (auto it = m_retryDueAt.constBegin(); it != m_retryDueAt.constEnd(); ++it)
        if (!next || it.value() < next) next = it.value();
    if (!next) { m_retryTimer.stop(); return; }
    const qint64 wait = qMax<qint64>(1000, next - QDateTime::currentMSecsSinceEpoch());
    m_retryTimer.setSingleShot(true);
    m_retryTimer.start(int(qMin<qint64>(wait, 24LL * 3600 * 1000)));
}

int GpgEngine::retryableOutboxCount()
{
    int n = 0;
    for (const QVariant &v : outboxAccounts()) {
        const quint64 acc = quint64(v.toMap().value(QStringLiteral("accountId")).toInt());
        if (!m_credBlocked.contains(acc) && !m_retryGivenUp.contains(acc))
            n += outboxCount(int(acc));
    }
    return n;
}

bool GpgEngine::retryOutbox(int accountId)
{
    QMailAccountId accId(static_cast<quint64>(accountId));
    if (!accId.isValid()) return false;

    qWarning() << "[send] retry for account" << accountId
               << "outbox holds" << outboxCount(accountId);
    transmitOutbox(accId);
    return true;
}

void GpgEngine::cancelRetries()
{
    if (m_retryDueAt.isEmpty()) return;
    m_retryDueAt.clear();
    m_retryStepOf.clear();
    m_retryTimer.stop();
    emit retryStopped(QStringLiteral("cancelled"));
}

int GpgEngine::minutesToNextRetry()
{
    if (!m_retryTimer.isActive()) return -1;
    return (m_retryTimer.remainingTime() + 59999) / 60000;
}

// Reasons retryStopped() carries, for the UI to put into words:
//   ""            nothing waits any more (sent)
//   "cancelled"   the user stopped the retries
//   "credentials" the system refused the account's sign-in
//   "exhausted"   the last scheduled attempt failed too
//   anything else the server's own words for a permanent refusal
void GpgEngine::onTransmitFailed(quint64 acc, const QString &error, int code)
{
    emit outboxChanged();
    if (isCredentialFailure(error, code)) {
        m_credBlocked.insert(acc);
        m_retryDueAt.remove(acc);
        armRetryTimer();
        qWarning() << "[send] sign-in for outgoing mail refused, account" << acc
                   << "- no automatic retry for it";
        emit retryStopped(QStringLiteral("credentials"));
        return;
    }
    if (isPermanentFailure(error, code)) {
        // The server said no, for good. Retrying cannot help and would only keep
        // re-offering a message it already judged — for THIS account.
        m_retryGivenUp.insert(acc);
        m_retryDueAt.remove(acc);
        armRetryTimer();
        emit retryStopped(error);
        qWarning() << "[send] permanent refusal, account" << acc << "- no automatic retry:" << error;
        return;
    }
    scheduleRetry(acc);
}

void GpgEngine::scheduleRetry(quint64 acc)
{
    if (!acc) return;
    rememberOutboxAccount(acc);
    const int step = m_retryStepOf.value(acc) + 1;       // 1-based attempt number
    if (step > kRetryCount) {
        m_retryGivenUp.insert(acc);
        m_retryDueAt.remove(acc);
        m_retryStepOf.remove(acc);
        armRetryTimer();
        emit retryStopped(QStringLiteral("exhausted"));
        qWarning() << "[send] retry schedule exhausted for account" << acc;
        return;
    }
    m_retryStepOf.insert(acc, step);
    const int minutes = kRetryMinutes[step - 1];
    m_retryDueAt.insert(acc, QDateTime::currentMSecsSinceEpoch() + qint64(minutes) * 60 * 1000);
    armRetryTimer();
    emit retryScheduled(step, kRetryCount, minutes);
    qWarning() << "[send] next automatic retry for account" << acc << "in" << minutes << "minutes";
}

// --- PGP/MIME signing (multipart/signed, RFC 3156) -------------------------

void GpgEngine::signPgpMime(int accountId, const QString &subject,
                            const QStringList &to, const QStringList &cc,
                            const QStringList &bcc, const QString &bodyText,
                            const QVariantList &attachments,
                            const QString &signFingerprint, const QString &passphrase,
                            const QString &fromAlias)
{
    if (signFingerprint.isEmpty()) {
        emit sendFinished(false, QStringLiteral("No signing key."));
        return;
    }
    const qint64 stamp = QDateTime::currentMSecsSinceEpoch();
    QByteArray inner = buildInnerMime(bodyText, attachments, stamp);
    // The CRLF that terminates the inner entity belongs to the MIME boundary
    // delimiter, NOT to the signed body (RFC 1847/3156). Drop exactly one trailing
    // CRLF, then sign those canonical bytes; the verifier reconstructs the same.
    QByteArray signedInner = inner;
    if (signedInner.endsWith("\r\n")) signedInner.chop(2);

    QByteArray sig;
    QString micalg, err;
    if (!signRaw(signedInner, signFingerprint, passphrase, &sig, &micalg, &err)) {
        emit sendFinished(false, err);
        return;
    }
    qWarning() << "[sign] detached sig (" << sig.size() << "bytes," << micalg
               << "); deferring QMF build, accountId=" << accountId;
    const QByteArray sigCrlf = toCrlf(sig);
    const bool hasAtt = !attachments.isEmpty();
    QTimer::singleShot(0, this, [this, accountId, subject, to, cc, bcc, signedInner, sigCrlf, micalg, hasAtt, fromAlias]() {
        finishSignedMimeSend(accountId, subject, to, cc, bcc, signedInner, sigCrlf, micalg, hasAtt, fromAlias);
    });
}

void GpgEngine::finishSignedMimeSend(int accountId, const QString &subject,
                                     const QStringList &to, const QStringList &cc,
                                     const QStringList &bcc, const QByteArray &signedInner,
                                     const QByteArray &signature, const QString &micalg,
                                     bool hasAttachments, const QString &fromAlias)
{
    const QMailAccountId accId(static_cast<quint64>(accountId));
    QMailAccount account(accId);
    const QString fromAddr = fromAlias.isEmpty() ? account.fromAddress().toString() : fromAlias;
    qWarning() << "[sign] building msg, account" << accountId << "from" << fromAddr;

    const QByteArray boundary = mimeBoundary();
    QByteArray rfc;
    rfc += "From: " + fromAddr.toUtf8() + "\r\n";
    rfc += "To: " + to.join(QStringLiteral(", ")).toUtf8() + "\r\n";
    if (!cc.isEmpty())  rfc += "Cc: " + cc.join(QStringLiteral(", ")).toUtf8() + "\r\n";
    if (!bcc.isEmpty()) rfc += "Bcc: " + bcc.join(QStringLiteral(", ")).toUtf8() + "\r\n";
    rfc += "Subject: " + subject.toUtf8() + "\r\n";
    rfc += "Date: " + QMailTimeStamp::currentDateTime().toString().toUtf8() + "\r\n";
    QString fromDomain = fromAddr.section('@', 1).trimmed();
    if (fromDomain.isEmpty()) fromDomain = QStringLiteral("localhost");
    rfc += "Message-ID: <" + QByteArray::number(QDateTime::currentMSecsSinceEpoch())
         + "." + QByteArray::number(signedInner.size()) + "s@" + fromDomain.toUtf8() + ">\r\n";
    // No User-Agent — see the encrypted send path above.
    rfc += "MIME-Version: 1.0\r\n";
    // micalg mirrors the hash the signing engine ACTUALLY used (from the sign
    // result) — required by RFC 3156 for verifiers that pre-select the digest.
    rfc += "Content-Type: multipart/signed; micalg=\""
         + (micalg.isEmpty() ? QByteArray("pgp-sha256") : micalg.toUtf8()) + "\";\r\n";
    rfc += " protocol=\"application/pgp-signature\";\r\n";
    rfc += " boundary=\"" + boundary + "\"\r\n";
    rfc += "\r\n";
    rfc += "This is an OpenPGP/MIME signed message (RFC 3156).\r\n\r\n";
    // Part 1: the EXACT signed bytes. The CRLF after it is the boundary's, not part
    // of the signed content (we chopped it off before signing).
    rfc += "--" + boundary + "\r\n";
    rfc += signedInner;
    rfc += "\r\n";
    // Part 2: the detached signature.
    rfc += "--" + boundary + "\r\n";
    rfc += "Content-Type: application/pgp-signature; name=\"signature.asc\"\r\n";
    rfc += "Content-Description: OpenPGP digital signature\r\n";
    rfc += "Content-Disposition: attachment; filename=\"signature.asc\"\r\n\r\n";
    rfc += signature;
    if (!signature.endsWith("\r\n")) rfc += "\r\n";
    rfc += "--" + boundary + "--\r\n";

    storeAndTransmit(accId, rfc, hasAttachments);
}

// --- diagnostics -----------------------------------------------------------

// Resolve one recipient key id against the keyring with full detail.
static QVariantMap describeRecipientKey(const QString &keyid)
{
    QVariantMap m;
    m[QStringLiteral("keyId")] = keyid;
    m[QStringLiteral("inKeyring")] = false;
    m[QStringLiteral("revoked")] = false;
    m[QStringLiteral("expired")] = false;
    m[QStringLiteral("hasSecret")] = false;
    m[QStringLiteral("uids")] = QStringList();
    m[QStringLiteral("created")] = QString();
    m[QStringLiteral("algo")] = QString();
    m[QStringLiteral("bits")] = QString();
    m[QStringLiteral("fpr")] = QString();

    std::unique_ptr<GpgME::Context> ctx = makeCtx();
    if (ctx) {
        ctx->setKeyListMode(GpgME::Local | GpgME::WithSecret);
        GpgME::Error kerr;
        const GpgME::Key key = ctx->key(keyid.toUtf8().constData(), kerr, false);
        if (!kerr && !key.isNull()) {
            m[QStringLiteral("inKeyring")] = true;
            m[QStringLiteral("revoked")] = key.isRevoked();
            m[QStringLiteral("expired")] = key.isExpired();
            m[QStringLiteral("hasSecret")] = key.hasSecret();
            const GpgME::Subkey pk = key.subkey(0);
            if (!pk.isNull()) {
                m[QStringLiteral("bits")] = QString::number(pk.length());
                m[QStringLiteral("algo")] = QString::fromUtf8(pk.publicKeyAlgorithmAsString());
                m[QStringLiteral("created")] = keyEpochDate(pk.creationTime());
                m[QStringLiteral("fpr")] = QString::fromUtf8(pk.fingerprint() ? pk.fingerprint() : "");
            }
            QStringList uids;
            for (const GpgME::UserID &u : key.userIDs()) {
                const QString us = QString::fromUtf8(u.id() ? u.id() : "").trimmed();
                if (!us.isEmpty() && !uids.contains(us)) uids.append(us);
            }
            m[QStringLiteral("uids")] = uids;
        }
    }

    QString status = QStringLiteral("valid");
    if (!m.value(QStringLiteral("inKeyring")).toBool()) status = QStringLiteral("not in keyring");
    else if (m.value(QStringLiteral("revoked")).toBool()) status = QStringLiteral("REVOKED");
    else if (m.value(QStringLiteral("expired")).toBool()) status = QStringLiteral("expired");
    m[QStringLiteral("status")] = status;
    return m;
}

QVariantMap GpgEngine::encryptionInfo(const QString &src)
{
    QVariantMap result;
    const bool looksInline = src.contains(QLatin1String("-----BEGIN PGP"));
    result[QStringLiteral("format")] = looksInline ? QStringLiteral("Inline PGP")
                                                    : QStringLiteral("PGP/MIME");
    result[QStringLiteral("found")] = false;
    result[QStringLiteral("canDecrypt")] = false;
    result[QStringLiteral("signedSeen")] = false;
    result[QStringLiteral("recipients")] = QVariantList();
    result[QStringLiteral("error")] = QString();

    QByteArray block;
    if (looksInline) {
        block = src.toUtf8();
    } else {
        QString path = src;
        if (path.startsWith(QStringLiteral("file://"))) path = path.mid(7);
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) {
            const QByteArray raw = f.readAll();
            f.close();
            int b = raw.indexOf("-----BEGIN PGP");
            block = (b >= 0) ? raw.mid(b) : raw;
        }
    }
    if (block.isEmpty()) {
        result[QStringLiteral("error")] = QStringLiteral("No PGP data found to inspect.");
        return result;
    }

    // A decrypt ATTEMPT with pinentry mode ERROR (never prompts, never uses a
    // passphrase): gpg reports the recipient key ids before it stops, and the
    // decrypt result carries them even when decryption fails (no secret key /
    // key locked). The plaintext, if any, is discarded.
    std::unique_ptr<GpgME::Context> ctx = makeCtx();
    if (!ctx) { result[QStringLiteral("error")] = QStringLiteral("GPGME context unavailable."); return result; }
    ctx->setPinentryMode(GpgME::Context::PinentryError);
    GpgME::Data din(block.constData(), static_cast<size_t>(block.size()), false);
    GpgME::Data dout;
    const std::pair<GpgME::DecryptionResult, GpgME::VerificationResult> res =
        ctx->decryptAndVerify(din, dout);

    QStringList keyIds;
    for (const GpgME::DecryptionResult::Recipient &r : res.first.recipients()) {
        const QString id = QString::fromUtf8(r.keyID() ? r.keyID() : "");
        if (!id.isEmpty() && !keyIds.contains(id)) keyIds.append(id);
    }
    // Signature visibility matches the old packet scan: an unencrypted signed
    // block shows its signature; one INSIDE ciphertext only after decryption.
    bool signedSeen = block.contains("-----BEGIN PGP SIGNED MESSAGE-----");
    if (!res.first.error() && res.second.numSignatures() > 0)
        signedSeen = true;
    result[QStringLiteral("signedSeen")] = signedSeen;
    result[QStringLiteral("found")] = !keyIds.isEmpty();

    QVariantList recips;
    bool canDecrypt = false;
    for (const QString &id : keyIds) {
        QVariantMap r = describeRecipientKey(id);
        if (r.value(QStringLiteral("hasSecret")).toBool()) canDecrypt = true;
        recips.append(r);
    }
    result[QStringLiteral("recipients")] = recips;
    result[QStringLiteral("canDecrypt")] = canDecrypt;
    return result;
}


// --- Alias addresses of an account -------------------------------------------
//
// The platform keeps them as the account service setting "emailAliases", which
// is exactly what the system's account settings page writes and what the mail
// framework reads back. Reading that key directly means our list and the
// platform's are one list, not two that can drift; it also works on targets
// whose mail framework has no alias call yet (that call is newer than the
// setting). We only ever read — a wrong write here would damage the account.

QStringList GpgEngine::accountAliases(const QString &accountAddress)
{
    QStringList out;
    const QString want = accountAddress.trimmed().toLower();
    if (want.isEmpty()) return out;

    Accounts::Manager mgr;
    const Accounts::AccountIdList ids = mgr.accountList();
    for (const Accounts::AccountId id : ids) {
        QScopedPointer<Accounts::Account> acc(mgr.account(id));
        if (acc.isNull()) continue;
        const Accounts::ServiceList services = acc->services();
        // The address and the aliases sit in the same service; check every
        // service of the account and take the one whose address matches.
        for (const Accounts::Service &svc : services) {
            acc->selectService(svc);
            const QString addr = acc->valueAsString(QStringLiteral("emailaddress")).trimmed();
            if (addr.isEmpty() || addr.toLower() != want) continue;
            const QVariant v = acc->value(QStringLiteral("emailAliases"));
            for (const QString &a : v.toStringList()) {
                const QString alias = a.trimmed();
                if (alias.isEmpty() || !alias.contains(QLatin1Char('@'))) continue;
                if (alias.toLower() == want) continue;          // that is the address itself
                if (!out.contains(alias, Qt::CaseInsensitive)) out << alias;
            }
        }
        acc->selectService();
    }
    return out;
}


// --- What the device asks of the system mail service -------------------------
//
// The service reserves one connection per folder an account watches for new
// mail (IMAP IDLE), counts those reservations process-wide, and refuses ALL of
// them once the total would pass this ceiling. The number is compiled into the
// service, not configurable, and it is the same on every device of this
// generation — it is quoted here so the delivery report can name the limit the
// device is measured against instead of leaving the user to guess.
//
// The count leaks: a reservation is not reliably returned when a connection
// drops, so the total creeps up over days of uptime until nothing may open at
// all. Restarting the service resets it. Fixed upstream in September 2026 by
// dropping the reservation scheme altogether.
static const int kPushConnectionCeiling = 10;

QVariantMap GpgEngine::mailPushSummary()
{
    QVariantMap out;
    int accounts = 0, pushAccounts = 0, folders = 0, pushOnly = 0;

    Accounts::Manager mgr;
    const Accounts::AccountIdList ids = mgr.accountList();
    for (const Accounts::AccountId id : ids) {
        QScopedPointer<Accounts::Account> acc(mgr.account(id));
        if (acc.isNull() || !acc->isEnabled()) continue;

        const Accounts::ServiceList services = acc->services();
        for (const Accounts::Service &svc : services) {
            acc->selectService(svc);
            if (acc->valueAsString(QStringLiteral("emailaddress")).trimmed().isEmpty())
                continue;
            ++accounts;

            // Same keys the service reads. The folder list is one string with
            // newline separators; the interval is seconds, 0 or less meaning
            // "no timed fetch at all" — such an account has push and nothing
            // else, and goes completely silent when push is refused.
            const QStringList push = acc->valueAsString(QStringLiteral("imap4/pushFolders"))
                    .split(QLatin1Char('\n'), QString::SkipEmptyParts);
            const bool pushOn = acc->valueAsString(
                        QStringLiteral("imap4/internalPushEnabledFromButeo")).toInt() != 0;
            const int interval = acc->valueAsString(QStringLiteral("imap4/checkInterval")).toInt();

            if (pushOn && !push.isEmpty()) {
                ++pushAccounts;
                folders += push.size();
                if (interval <= 0) ++pushOnly;
            }
            break;      // one mail service per account
        }
        acc->selectService();
    }

    out.insert(QStringLiteral("accounts"), accounts);
    out.insert(QStringLiteral("pushAccounts"), pushAccounts);
    out.insert(QStringLiteral("pushFolders"), folders);
    out.insert(QStringLiteral("pushOnlyAccounts"), pushOnly);
    out.insert(QStringLiteral("ceiling"), kPushConnectionCeiling);
    return out;
}

// --- Remembered addresses (our own address cache) ---------------------------
//
// A list the user fills deliberately. It is stored as plain JSON with mode
// 0600 — deliberately, not for lack of means: the very same addresses already
// sit in clear text in every message on the device, in the platform's own
// address book (which is even world-readable), and in the envelope of anything
// the user sends. A passphrase on this one copy would buy no secrecy that the
// device does not already give away, and would cost a prompt every session.
// The file mode keeps other users out; the sandbox keeps other apps out.

QString GpgEngine::addressStorePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/addresses.json");
}

void GpgEngine::loadAddressStore()
{
    if (m_addrLoaded) return;
    m_addrLoaded = true;                       // a missing file is an empty list
    QFile f(addressStorePath());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QByteArray raw = f.readAll();
    f.close();

    const QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isArray()) return;
    const QJsonArray arr = doc.array();
    for (int i = 0; i < arr.size(); ++i) {
        const QJsonObject o = arr.at(i).toObject();
        const QString addr = o.value(QStringLiteral("address")).toString().trimmed();
        if (addr.isEmpty()) continue;
        QVariantMap m;
        m[QStringLiteral("address")] = addr;
        m[QStringLiteral("name")]    = o.value(QStringLiteral("name")).toString();
        m[QStringLiteral("added")]   = o.value(QStringLiteral("added")).toString();
        m_addresses << m;
    }
}

bool GpgEngine::writeAddressStore()
{
    QJsonArray arr;
    for (const QVariant &v : m_addresses) {
        const QVariantMap m = v.toMap();
        QJsonObject o;
        o[QStringLiteral("address")] = m.value(QStringLiteral("address")).toString();
        o[QStringLiteral("name")]    = m.value(QStringLiteral("name")).toString();
        o[QStringLiteral("added")]   = m.value(QStringLiteral("added")).toString();
        arr.append(o);
    }
    const QByteArray payload = QJsonDocument(arr).toJson(QJsonDocument::Compact);

    // Write beside the target and rename, so a failure never truncates a list
    // that is already there.
    const QString path = addressStorePath();
    const QString tmp = path + QStringLiteral(".new");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    const bool written = f.write(payload) == payload.size() && f.flush();
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    f.close();
    if (!written) { QFile::remove(tmp); return false; }
    QFile::remove(path);
    if (!QFile::rename(tmp, path)) { QFile::remove(tmp); return false; }
    return true;
}

QVariantList GpgEngine::rememberedAddresses()
{
    loadAddressStore();
    return m_addresses;
}

bool GpgEngine::rememberAddress(const QString &address, const QString &name)
{
    loadAddressStore();
    const QString addr = address.trimmed();
    if (addr.isEmpty() || !addr.contains(QLatin1Char('@'))) return false;

    for (int i = 0; i < m_addresses.size(); ++i) {   // update, never duplicate
        QVariantMap m = m_addresses.at(i).toMap();
        if (m.value(QStringLiteral("address")).toString().compare(addr, Qt::CaseInsensitive) == 0) {
            if (name.trimmed().isEmpty()) return true;
            m[QStringLiteral("name")] = name.trimmed();
            m_addresses[i] = m;
            return writeAddressStore();
        }
    }
    QVariantMap m;
    m[QStringLiteral("address")] = addr;
    m[QStringLiteral("name")]    = name.trimmed();
    m[QStringLiteral("added")]   = QDateTime::currentDateTime().toString(Qt::ISODate);
    m_addresses << m;
    return writeAddressStore();
}

bool GpgEngine::forgetAddress(const QString &address)
{
    loadAddressStore();
    const QString addr = address.trimmed();
    for (int i = 0; i < m_addresses.size(); ++i) {
        if (m_addresses.at(i).toMap().value(QStringLiteral("address")).toString()
                .compare(addr, Qt::CaseInsensitive) == 0) {
            m_addresses.removeAt(i);
            return writeAddressStore();
        }
    }
    return false;
}

// --- "verified signed" memory (persisted) ----------------------------------

static QString signedStorePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/signed.ini");
}

void GpgEngine::rememberSigned(int messageId, const QString &signer)
{
    if (messageId <= 0) return;
    QSettings s(signedStorePath(), QSettings::IniFormat);
    s.setValue(QString::number(messageId),
               signer.isEmpty() ? QStringLiteral("signed") : signer);
    s.sync();
    emit signedChanged();
}

bool GpgEngine::isSigned(int messageId)
{
    if (messageId <= 0) return false;
    QSettings s(signedStorePath(), QSettings::IniFormat);
    return s.contains(QString::number(messageId));
}

QString GpgEngine::signerOf(int messageId)
{
    QSettings s(signedStorePath(), QSettings::IniFormat);
    return s.value(QString::number(messageId)).toString();
}

// --- default sending account (persisted) -----------------------------------

int GpgEngine::defaultAccountId()
{
    QSettings s(signedStorePath(), QSettings::IniFormat);
    return s.value(QStringLiteral("defaultAccountId"), 0).toInt();
}

void GpgEngine::setDefaultAccountId(int accountId)
{
    QSettings s(signedStorePath(), QSettings::IniFormat);
    if (s.value(QStringLiteral("defaultAccountId"), 0).toInt() == accountId) return;
    s.setValue(QStringLiteral("defaultAccountId"), accountId);
    s.sync();
    emit defaultAccountChanged();
}

bool GpgEngine::smimeEnabled()
{
    QSettings s(signedStorePath(), QSettings::IniFormat);
    return s.value(QStringLiteral("smimeEnabled"), false).toBool();   // opt-in
}

void GpgEngine::setSmimeEnabled(bool on)
{
    QSettings s(signedStorePath(), QSettings::IniFormat);
    if (s.value(QStringLiteral("smimeEnabled"), false).toBool() == on) return;
    s.setValue(QStringLiteral("smimeEnabled"), on);
    s.sync();
    emit smimeEnabledChanged();
}

// --- raw headers + sender reputation ---------------------------------------

// Resolve a stored message id to its on-disk RFC822 content file via the QMF
// SQLite store (read-only) — WITHOUT constructing a QMailMessage (that freezes
// the app, see memory note).
static QString messageFilePath(int messageId)
{
    return qmfMessageFile(messageId);
}

static QByteArray readHeaderBlock(int messageId)
{
    const QString path = messageFilePath(messageId);
    if (path.isEmpty()) return QByteArray();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QByteArray();
    const QByteArray raw = f.read(512 * 1024);   // headers sit at the top
    f.close();
    int sep = raw.indexOf("\r\n\r\n");
    if (sep < 0) sep = raw.indexOf("\n\n");
    return sep >= 0 ? raw.left(sep) : raw;
}

// Unique domains of http(s) links in a message body (for URL-reputation checks
// without any third-party scanner — we just DNSBL the domains ourselves).
static QStringList extractLinkDomains(const QByteArray &body)
{
    QStringList domains;
    const QString s = QString::fromUtf8(body);
    QRegExp re(QStringLiteral("https?://([A-Za-z0-9.\\-]+)"));
    int pos = 0;
    while ((pos = re.indexIn(s, pos)) >= 0) {
        QString d = re.cap(1).toLower();
        while (d.endsWith(QLatin1Char('.'))) d.chop(1);
        // keep only real domains (a dot, not an IP literal is fine too)
        if (!d.isEmpty() && d.contains(QLatin1Char('.')) && !domains.contains(d))
            domains << d;
        pos += re.matchedLength();
        if (domains.size() >= 20) break;
    }
    return domains;
}

QString GpgEngine::rawHeaders(int messageId)
{
    const QByteArray block = readHeaderBlock(messageId);
    if (block.isEmpty())
        return QStringLiteral("(Could not read the raw headers for this message.)");
    QString out;
    const QString unf = unfoldHeaders(block);   // one logical header per line
    for (const QString &lineRaw : unf.split('\n')) {
        QString line;
        for (QChar ch : lineRaw) {
            const ushort u = ch.unicode();
            if (u == '\t') line += QLatin1Char(' ');
            else if (u >= 32 && u < 127) line += ch;
            else line += QLatin1Char('.');
        }
        line = line.trimmed();
        if (line.isEmpty()) continue;
        for (int p = 0; p < line.length(); p += 40)   // hard-wrap (safe render)
            out += line.mid(p, 40) + QLatin1Char('\n');
    }
    return out;
}

static QString emailIn(const QString &headerVal)
{
    int lt = headerVal.indexOf(QLatin1Char('<'));
    int gt = headerVal.indexOf(QLatin1Char('>'), lt + 1);
    if (lt >= 0 && gt > lt) return headerVal.mid(lt + 1, gt - lt - 1).trimmed();
    QRegExp re(QStringLiteral("[\\w.+%-]+@[\\w.-]+"));
    if (re.indexIn(headerVal) >= 0) return re.cap(0);
    return headerVal.trimmed();
}
static QString domainOf(const QString &addr)
{
    const int at = addr.lastIndexOf(QLatin1Char('@'));
    if (at < 0) return QString();
    return addr.mid(at + 1).section(QRegExp(QStringLiteral("[ >;\"]")), 0, 0).toLower();
}
static QString authKv(const QString &s, const QString &key)
{
    const int p = s.indexOf(key);
    if (p < 0) return QString();
    QString rest = s.mid(p + key.length()).trimmed();
    int e = rest.length();
    for (int i = 0; i < rest.length(); ++i) {
        const QChar c = rest[i];
        if (c == ' ' || c == ';' || c == '(' || c == ',') { e = i; break; }
    }
    return rest.left(e);
}

QVariantMap GpgEngine::analyzeSender(int messageId)
{
    QVariantMap m;
    const QByteArray block = readHeaderBlock(messageId);
    m[QStringLiteral("rawText")] = rawHeaders(messageId);
    if (block.isEmpty()) { m[QStringLiteral("error")] = QStringLiteral("no headers"); return m; }

    const QString h = unfoldHeaders(block);
    const QString fromEmail = emailIn(headerValue(h, QStringLiteral("from")));
    const QString fromDomain = domainOf(fromEmail);
    const QString returnPath = emailIn(headerValue(h, QStringLiteral("return-path")));
    const QString rpDomain = domainOf(returnPath);

    const QString ar = headerValue(h, QStringLiteral("authentication-results")).toLower();
    QString spf = authKv(ar, QStringLiteral("spf="));
    QString dkim = authKv(ar, QStringLiteral("dkim="));
    QString dmarc = authKv(ar, QStringLiteral("dmarc="));
    if (spf.isEmpty()) {
        const QString rs = headerValue(h, QStringLiteral("received-spf")).toLower();
        if (!rs.isEmpty()) spf = rs.section(QLatin1Char(' '), 0, 0);
    }

    const QString recv = headerValue(h, QStringLiteral("received"));   // topmost = sender hop
    QString originIp, originHost;
    // Only the address in square brackets: the receiving server writes it from
    // the connection itself ("from <HELO> (<rDNS> [<IP>])"). The HELO name in
    // front of it is whatever the sender chose to say — an address from a
    // domain's SPF range put there made a forged mail show "SPF: pass".
    // Inside the parentheses: the HELO may itself be an address literal
    // ("EHLO [1.2.3.4]", RFC 5321) and so come in brackets too.
    QRegExp ipRe(QStringLiteral("\\([^()]*\\[(?:IPv6:)?([0-9a-fA-F:.]+)\\]"));
    if (ipRe.indexIn(recv) >= 0) {
        const QHostAddress a(ipRe.cap(1));
        if (a.protocol() == QAbstractSocket::IPv4Protocol) originIp = a.toString();
    }
    QRegExp fromRe(QStringLiteral("from\\s+([A-Za-z0-9.\\-]+)"));
    if (fromRe.indexIn(recv) >= 0) originHost = fromRe.cap(1);

    m[QStringLiteral("from")] = fromEmail;
    m[QStringLiteral("fromDomain")] = fromDomain;
    m[QStringLiteral("returnPath")] = returnPath;
    m[QStringLiteral("returnPathDomain")] = rpDomain;
    m[QStringLiteral("spf")] = spf;
    m[QStringLiteral("dkim")] = dkim;
    m[QStringLiteral("dmarc")] = dmarc;
    // DKIM signing domain (d=) — for DMARC alignment + the active check.
    QString dkimDomain;
    const QString dkimSig = headerValue(h, QStringLiteral("dkim-signature"));
    for (const QString &tok : dkimSig.split(QLatin1Char(';'))) {
        const QString tt = tok.trimmed();
        if (tt.startsWith(QStringLiteral("d="), Qt::CaseInsensitive)) {
            dkimDomain = tt.mid(2).trimmed().toLower(); break;
        }
    }
    m[QStringLiteral("dkimDomain")] = dkimDomain;
    m[QStringLiteral("originIp")] = originIp;
    m[QStringLiteral("originHost")] = originHost;
    m[QStringLiteral("mismatch")] = (!fromDomain.isEmpty() && !rpDomain.isEmpty()
                                     && fromDomain != rpDomain);

    // Link domains from the body (for URL-reputation via DNSBL). Encrypted mails
    // have ciphertext bodies → no URLs found, which is fine.
    QStringList linkDomains;
    const QString path = messageFilePath(messageId);
    if (!path.isEmpty()) {
        QFile bf(path);
        if (bf.open(QIODevice::ReadOnly)) {
            const QByteArray all = bf.read(1024 * 1024);
            bf.close();
            int sep = all.indexOf("\r\n\r\n"); int sl = 4;
            if (sep < 0) { sep = all.indexOf("\n\n"); sl = 2; }
            linkDomains = extractLinkDomains(sep >= 0 ? all.mid(sep + sl) : all);
        }
    }
    m[QStringLiteral("linkDomains")] = linkDomains;
    m[QStringLiteral("error")] = QString();
    return m;
}

// --- Templates ---------------------------------------------------------------

int GpgEngine::templatesFolderId(int accountId, bool create)
{
    Q_UNUSED(accountId)
    Q_UNUSED(create)
    // Templates now live in the shared LOCAL storage folder (id 1), NOT a per-account
    // child folder. A per-account "Templates" folder got DELETED by "Sync folders":
    // an IMAP folder-list sync reconciles away any local folder the server doesn't
    // know (confirmed on device: create template → Sync folders → folder gone). Not
    // setting SynchronizationEnabled was NOT enough. Folder 1 (the messageserver's
    // local storage / outbox fallback) always exists and is never folder-synced.
    // Templates are tagged (sfmail-template=1) + scoped by parentAccountId so
    // listTemplates can pick them out from transient outgoing mail also in folder 1.
    return 1;
}

int GpgEngine::saveTemplate(int accountId, const QString &subject,
                            const QStringList &to, const QStringList &cc,
                            const QStringList &bcc, const QString &body,
                            const QString &cryptoKind, bool encrypt, bool sign)
{
    const QMailAccountId accId(static_cast<quint64>(accountId));
    if (!accId.isValid()) return 0;
    QMailAccount account(accId);
    const QString fromAddr = account.fromAddress().toString();

    // Build a plain text/plain RFC2822 ourselves and parse via fromRfc2822 — like
    // the send path: incremental QMailMessage content setters can block the GUI
    // thread on this device (see qmf-send-im-app-prozess-blockiert).
    QByteArray rfc;
    rfc += "From: " + fromAddr.toUtf8() + "\r\n";
    if (!to.isEmpty())  rfc += "To: "  + to.join(QStringLiteral(", ")).toUtf8()  + "\r\n";
    if (!cc.isEmpty())  rfc += "Cc: "  + cc.join(QStringLiteral(", ")).toUtf8()  + "\r\n";
    if (!bcc.isEmpty()) rfc += "Bcc: " + bcc.join(QStringLiteral(", ")).toUtf8() + "\r\n";
    rfc += "Subject: " + subject.toUtf8() + "\r\n";
    rfc += "Date: " + QMailTimeStamp::currentDateTime().toString().toUtf8() + "\r\n";
    rfc += "MIME-Version: 1.0\r\n";
    rfc += "Content-Type: text/plain; charset=UTF-8\r\n";
    rfc += "Content-Transfer-Encoding: 8bit\r\n";
    rfc += "\r\n";
    rfc += body.toUtf8();

    // Heap-allocate and never delete — same QMF ABI-shim destructor UAF as the send
    // path (see qmf-abi-shim-5-0-build-auf-5-1). Templates are saved rarely.
    QMailMessage *m = new QMailMessage(QMailMessage::fromRfc2822(rfc));
    // LOCAL storage folder (id 1) — never folder-synced, so "Sync folders" can't
    // delete our templates. Built NUMERICALLY (the PredefinedFolderId ctor blocks
    // the GUI thread here). parentAccountId MUST be the real mail account: folder 1
    // is shared local storage and QMailStore REQUIRES a valid parent account
    // (setting it invalid → addMessage ConstraintFailure — the 0.3.97 regression).
    // The template still can't leak into a mailbox view because it carries NO Inbox/
    // Draft/Sent/Trash/Outbox status (POP3 filters those by status).
    m->setParentAccountId(accId);
    m->setParentFolderId(QMailFolderId(static_cast<quint64>(1)));
    // DELIBERATELY only ContentAvailable|Read — NO Draft/Sent/Trash/Outbox/Outgoing
    // status (on POP3 the standard-folder views filter by STATUS).
    m->setStatus(QMailMessage::ContentAvailable, true);
    m->setStatus(QMailMessage::Read, true);
    // Marker so listTemplates can tell templates apart from transient outgoing mail
    // also in folder 1; keep the account field too (belt-and-suspenders scoping).
    m->setCustomField(QStringLiteral("sfmail-template"), QStringLiteral("1"));
    m->setCustomField(QStringLiteral("sfmail-tmpl-account"), QString::number(accountId));
    m->setCustomField(QStringLiteral("sfmail-crypto"), cryptoKind);
    m->setCustomField(QStringLiteral("sfmail-encrypt"), encrypt ? QStringLiteral("1") : QStringLiteral("0"));
    m->setCustomField(QStringLiteral("sfmail-sign"), sign ? QStringLiteral("1") : QStringLiteral("0"));
    const bool ok = QMailStore::instance()->addMessage(m);
    qWarning() << "[tmpl] saveTemplate addMessage ok=" << ok << "acct=" << accountId
               << "storeErr=" << static_cast<int>(QMailStore::instance()->lastError());
    if (!ok)
        return 0;
    return static_cast<int>(m->id().toULongLong());
}

QVariantMap GpgEngine::templateInfo(int messageId)
{
    QVariantMap out;
    const QMailMessageId mid(static_cast<quint64>(messageId));
    if (!mid.isValid()) return out;

    // Subject + crypto choice come from metadata (QMF decodes the subject for us,
    // and custom fields are stored/read reliably). Metadata-only load is safe.
    QMailMessageMetaData meta(mid);
    out[QStringLiteral("subject")] = meta.subject();
    out[QStringLiteral("cryptoKind")] = meta.customField(QStringLiteral("sfmail-crypto"));
    out[QStringLiteral("encrypt")] = (meta.customField(QStringLiteral("sfmail-encrypt")) == QStringLiteral("1"));
    out[QStringLiteral("sign")]    = (meta.customField(QStringLiteral("sfmail-sign")) == QStringLiteral("1"));

    // To/Cc/Bcc + body: read the stored message file directly (loading a full
    // QMailMessage in the plugin can freeze the GUI — qmailmessage-im-plugin-...).
    QStringList to, cc, bcc;
    QString bodyText;
    const QString path = messageFilePath(messageId);
    if (!path.isEmpty()) {
        QFile bf(path);
        if (bf.open(QIODevice::ReadOnly)) {
            const QByteArray all = bf.readAll();
            bf.close();
            int sep = all.indexOf("\r\n\r\n"); int sl = 4;
            if (sep < 0) { sep = all.indexOf("\n\n"); sl = 2; }
            const QByteArray head = sep >= 0 ? all.left(sep) : all;
            QByteArray raw = sep >= 0 ? all.mid(sep + sl) : QByteArray();
            const QString unf = unfoldHeaders(head);
            const QString lower = unf.toLower();
            if (lower.contains(QStringLiteral("quoted-printable")))
                raw = decodeQuotedPrintable(raw);
            else if (lower.contains(QStringLiteral("content-transfer-encoding: base64")))
                raw = QByteArray::fromBase64(raw);
            bodyText = QString::fromUtf8(raw);

            auto splitAddrs = [](const QString &v) {
                QStringList o;
                for (const QString &p : v.split(QLatin1Char(',')))
                    if (!p.trimmed().isEmpty()) o << p.trimmed();
                return o;
            };
            for (const QString &line : unf.split(QLatin1Char('\n'))) {
                const QString low = line.toLower();
                if (low.startsWith(QStringLiteral("to:")))  to  = splitAddrs(line.mid(3));
                else if (low.startsWith(QStringLiteral("cc:")))  cc  = splitAddrs(line.mid(3));
                else if (low.startsWith(QStringLiteral("bcc:"))) bcc = splitAddrs(line.mid(4));
            }
        }
    }
    out[QStringLiteral("to")]  = to;
    out[QStringLiteral("cc")]  = cc;
    out[QStringLiteral("bcc")] = bcc;
    out[QStringLiteral("body")] = bodyText;
    return out;
}

QVariantList GpgEngine::listTemplates(int accountId)
{
    QVariantList out;
    // Templates live in the local storage folder (id 1) — see templatesFolderId().
    const QMailMessageKey key =
        QMailMessageKey::parentFolderId(QMailFolderId(static_cast<quint64>(1)));
    const QMailMessageIdList ids = QMailStore::instance()->queryMessages(key);
    const quint64 acct = static_cast<quint64>(accountId);
    // Newest first (the store hands them back oldest-first).
    for (int i = ids.size() - 1; i >= 0; --i) {
        const QMailMessageId id = ids.at(i);
        QMailMessageMetaData meta(id);   // metadata-only load is safe in the plugin
        // Folder 1 also holds transient outgoing mail — take only our templates,
        // scoped to this account by parentAccountId (matches how saveTemplate stores
        // them). The sfmail-tmpl-account field is a redundant fallback.
        if (meta.customField(QStringLiteral("sfmail-template")) != QStringLiteral("1")) continue;
        if (meta.parentAccountId().toULongLong() != acct) continue;
        QVariantMap m;
        m[QStringLiteral("id")] = static_cast<int>(id.toULongLong());
        m[QStringLiteral("subject")] = meta.subject();
        m[QStringLiteral("cryptoKind")] = meta.customField(QStringLiteral("sfmail-crypto"));
        m[QStringLiteral("encrypt")] =
            (meta.customField(QStringLiteral("sfmail-encrypt")) == QStringLiteral("1"));
        m[QStringLiteral("sign")] =
            (meta.customField(QStringLiteral("sfmail-sign")) == QStringLiteral("1"));
        out << m;
    }
    qWarning() << "[tmpl] listTemplates acct=" << accountId
               << "folder1msgs=" << ids.size() << "templatesFound=" << out.size();
    return out;
}

bool GpgEngine::deleteTemplate(int messageId)
{
    const QMailMessageId mid(static_cast<quint64>(messageId));
    if (!mid.isValid()) return false;
    // Local template — never leave a server removal record.
    return QMailStore::instance()->removeMessage(mid, QMailStore::NoRemovalRecord);
}

int GpgEngine::saveDraft(int accountId, const QString &subject,
                         const QStringList &to, const QStringList &cc,
                         const QStringList &bcc, const QString &body,
                         const QString &cryptoKind, bool encrypt, bool sign)
{
    const QMailAccountId accId(static_cast<quint64>(accountId));
    if (!accId.isValid()) return 0;
    QMailAccount account(accId);
    const QString fromAddr = account.fromAddress().toString();

    // Self-built text/plain RFC2822 parsed via fromRfc2822 — like the send and
    // template paths. Incremental QMailMessage content setters (and the native
    // EmailMessage.saveDraft()) can block/crash the GUI thread on this device
    // (see qmf-send-im-app-prozess-blockiert, qmf-abi-shim-5-0-build-auf-5-1).
    QByteArray rfc;
    rfc += "From: " + fromAddr.toUtf8() + "\r\n";
    if (!to.isEmpty())  rfc += "To: "  + to.join(QStringLiteral(", ")).toUtf8()  + "\r\n";
    if (!cc.isEmpty())  rfc += "Cc: "  + cc.join(QStringLiteral(", ")).toUtf8()  + "\r\n";
    if (!bcc.isEmpty()) rfc += "Bcc: " + bcc.join(QStringLiteral(", ")).toUtf8() + "\r\n";
    rfc += "Subject: " + subject.toUtf8() + "\r\n";
    rfc += "Date: " + QMailTimeStamp::currentDateTime().toString().toUtf8() + "\r\n";
    rfc += "MIME-Version: 1.0\r\n";
    rfc += "Content-Type: text/plain; charset=UTF-8\r\n";
    rfc += "Content-Transfer-Encoding: 8bit\r\n";
    rfc += "\r\n";
    rfc += body.toUtf8();

    // Heap-allocate and never delete — same QMF ABI-shim destructor UAF as the
    // send path. Drafts are saved rarely.
    QMailMessage *m = new QMailMessage(QMailMessage::fromRfc2822(rfc));
    m->setParentAccountId(accId);
    // Put it in the account's Drafts folder so it shows in the Drafts view. If the
    // account has none, fall back to the shared local folder (id 1), built
    // NUMERICALLY (the PredefinedFolderId ctor blocks the GUI thread here). The
    // Draft status flag is what the Drafts view filters on for POP3, where all
    // standard-folder mail lives in one physical local folder.
    QMailFolderId drafts = account.standardFolder(QMailFolder::DraftsFolder);
    if (!drafts.isValid()) drafts = QMailFolderId(static_cast<quint64>(1));
    m->setParentFolderId(drafts);
    m->setStatus(QMailMessage::ContentAvailable, true);
    m->setStatus(QMailMessage::Read, true);
    m->setStatus(QMailMessage::Draft, true);
    // Remember the crypto choice so editing the draft restores it (reuses the
    // template custom-field names, read back by templateInfo()).
    m->setCustomField(QStringLiteral("sfmail-crypto"), cryptoKind);
    m->setCustomField(QStringLiteral("sfmail-encrypt"), encrypt ? QStringLiteral("1") : QStringLiteral("0"));
    m->setCustomField(QStringLiteral("sfmail-sign"), sign ? QStringLiteral("1") : QStringLiteral("0"));
    if (!QMailStore::instance()->addMessage(m))
        return 0;
    return static_cast<int>(m->id().toULongLong());
}

bool GpgEngine::deleteDraft(int messageId)
{
    const QMailMessageId mid(static_cast<quint64>(messageId));
    if (!mid.isValid()) return false;
    // Draft was created locally by us — remove without a server removal record.
    return QMailStore::instance()->removeMessage(mid, QMailStore::NoRemovalRecord);
}

void GpgEngine::checkBlacklists(const QString &ip, const QString &domain, const QStringList &linkDomains)
{
    QList<QPair<QString, QString>> queries;   // (display name, DNS name)
    if (!ip.isEmpty()) {
        const QStringList o = ip.split(QLatin1Char('.'));
        if (o.size() == 4) {
            const QString rev = o[3] + "." + o[2] + "." + o[1] + "." + o[0];
            queries << qMakePair(QStringLiteral("Spamhaus ZEN (IP)"), rev + ".zen.spamhaus.org");
            queries << qMakePair(QStringLiteral("SpamCop (IP)"), rev + ".bl.spamcop.net");
            queries << qMakePair(QStringLiteral("Barracuda (IP)"), rev + ".b.barracudacentral.org");
        }
    }
    auto addDomain = [&queries](const QString &d, const QString &label) {
        queries << qMakePair(label + QStringLiteral(" @ Spamhaus DBL"), d + ".dbl.spamhaus.org");
        queries << qMakePair(label + QStringLiteral(" @ SURBL"), d + ".multi.surbl.org");
        queries << qMakePair(label + QStringLiteral(" @ URIBL"), d + ".multi.uribl.com");
    };
    if (!domain.isEmpty()) addDomain(domain, QStringLiteral("Domain ") + domain);
    int linkCount = 0;
    for (const QString &ld : linkDomains) {
        if (ld.compare(domain, Qt::CaseInsensitive) == 0) continue;   // already done
        addDomain(ld, QStringLiteral("Link ") + ld);
        if (++linkCount >= 6) break;   // cap
    }
    m_blPending = queries.size();
    if (m_blPending == 0) { emit blacklistDone(); return; }

    for (const auto &qp : queries) {
        QDnsLookup *l = new QDnsLookup(QDnsLookup::A, qp.second, this);
        const QString name = qp.first;
        connect(l, &QDnsLookup::finished, this, [this, l, name]() {
            QString status, detail;
            if (l->error() == QDnsLookup::NoError && !l->hostAddressRecords().isEmpty()) {
                status = QStringLiteral("listed");
                QStringList a;
                for (const QDnsHostAddressRecord &r : l->hostAddressRecords())
                    a << r.value().toString();
                detail = a.join(QStringLiteral(", "));
            } else if (l->error() == QDnsLookup::NotFoundError) {
                status = QStringLiteral("clean");
                detail = QStringLiteral("not listed");
            } else {
                status = QStringLiteral("unknown");
                detail = l->errorString();
            }
            emit blacklistResult(name, status, detail);
            l->deleteLater();
            if (--m_blPending == 0) emit blacklistDone();
        });
        l->lookup();
    }
}

// --- active SPF + DMARC verification (DNS only) -----------------------------

static bool ipInCidr(const QString &ipStr, const QString &cidr)
{
    const QHostAddress ip(ipStr);
    if (ip.isNull()) return false;
    if (cidr.contains(QLatin1Char('/'))) {
        const QStringList p = cidr.split(QLatin1Char('/'));
        const QHostAddress net(p.value(0));
        bool ok = false; const int bits = p.value(1).toInt(&ok);
        if (net.isNull() || !ok) return false;
        return ip.isInSubnet(net, bits);
    }
    const QHostAddress single(cidr);
    return !single.isNull() && single == ip;
}

static QString orgDomain(const QString &d)
{
    const QStringList p = d.toLower().split(QLatin1Char('.'), QString::SkipEmptyParts);
    if (p.size() <= 2) return d.toLower();
    return p.at(p.size() - 2) + QLatin1Char('.') + p.at(p.size() - 1);
}

static QString txtStarting(QDnsLookup *l, const QString &prefix)
{
    for (const QDnsTextRecord &r : l->textRecords()) {
        QByteArray joined;
        for (const QByteArray &c : r.values()) joined += c;
        const QString s = QString::fromUtf8(joined);
        if (s.startsWith(prefix, Qt::CaseInsensitive)) return s;
    }
    return QString();
}

void GpgEngine::spfDone()
{
    if (--m_spfPending <= 0) finalizeSpf();
}

void GpgEngine::spfFetchRecord(const QString &domain, bool topLevel)
{
    if (m_spfBudget-- <= 0) { spfDone(); return; }
    QDnsLookup *l = new QDnsLookup(QDnsLookup::TXT, domain, this);
    connect(l, &QDnsLookup::finished, this, [this, l, topLevel]() {
        if (l->error() == QDnsLookup::NoError) {
            const QString rec = txtStarting(l, QStringLiteral("v=spf1"));
            if (!rec.isEmpty()) spfEval(rec, topLevel);
        }
        l->deleteLater();
        spfDone();
    });
    l->lookup();
}

void GpgEngine::spfEval(const QString &record, bool topLevel)
{
    const QStringList toks = record.split(QRegExp(QStringLiteral("\\s+")), QString::SkipEmptyParts);
    for (const QString &raw : toks) {
        if (raw.compare(QStringLiteral("v=spf1"), Qt::CaseInsensitive) == 0) continue;
        QString t = raw;
        QChar qual = QLatin1Char('+');
        if (t.startsWith('+') || t.startsWith('-') || t.startsWith('~') || t.startsWith('?')) {
            qual = t.at(0); t = t.mid(1);
        }
        const QString lower = t.toLower();
        if (lower.startsWith(QStringLiteral("ip4:"))) {
            if (qual == QLatin1Char('+') && ipInCidr(m_spfIp, t.mid(4))) m_spfMatched = true;
        } else if (lower.startsWith(QStringLiteral("a:"))) {
            if (m_spfBudget-- > 0) {
                m_spfPending++;
                QDnsLookup *al = new QDnsLookup(QDnsLookup::A, t.mid(2), this);
                const QChar q = qual;
                connect(al, &QDnsLookup::finished, this, [this, al, q]() {
                    for (const QDnsHostAddressRecord &r : al->hostAddressRecords())
                        if (q == QLatin1Char('+') && r.value().toString() == m_spfIp) m_spfMatched = true;
                    al->deleteLater(); spfDone();
                });
                al->lookup();
            }
        } else if (lower.startsWith(QStringLiteral("include:"))) {
            const QString dom = t.mid(8);
            if (!dom.isEmpty()) { m_spfPending++; spfFetchRecord(dom, false); }
        } else if (lower.startsWith(QStringLiteral("redirect="))) {
            const QString dom = t.mid(9);
            if (!dom.isEmpty()) { m_spfPending++; spfFetchRecord(dom, true); }
        } else if (lower == QStringLiteral("all")) {
            if (topLevel) m_spfTopQualifier = QString(qual);
        }
        // mx / ptr / exists / ip6 are best-effort (not evaluated)
    }
}

void GpgEngine::finalizeSpf()
{
    if (m_spfFinalized) return;
    if (m_spfPending > 0) return;
    m_spfFinalized = true;
    QString result;
    if (m_spfMatched) result = QStringLiteral("pass");
    else if (m_spfTopQualifier == QStringLiteral("-")) result = QStringLiteral("fail");
    else if (m_spfTopQualifier == QStringLiteral("~")) result = QStringLiteral("softfail");
    else if (m_spfTopQualifier == QStringLiteral("?")) result = QStringLiteral("neutral");
    else result = QStringLiteral("none");
    m_authSpfResult = result;
    emit spfResult(result, m_spfMatched ? QStringLiteral("sender IP authorised by SPF")
                                        : QStringLiteral("IP not matched; policy is '%1all'").arg(m_spfTopQualifier));
    checkDmarc();
}

void GpgEngine::checkDmarc()
{
    if (m_authFrom.isEmpty()) { emit dmarcResult(QStringLiteral("—"), QStringLiteral("—"), QString()); return; }
    QDnsLookup *l = new QDnsLookup(QDnsLookup::TXT, QStringLiteral("_dmarc.") + m_authFrom, this);
    connect(l, &QDnsLookup::finished, this, [this, l]() {
        QString rec;
        if (l->error() == QDnsLookup::NoError) rec = txtStarting(l, QStringLiteral("v=DMARC1"));
        l->deleteLater();
        if (rec.isEmpty()) {
            emit dmarcResult(QStringLiteral("no DMARC record"), QStringLiteral("fail"),
                             QStringLiteral("This domain publishes no DMARC policy."));
            return;
        }
        QString p = authKv(rec.toLower(), QStringLiteral("p="));
        if (p.isEmpty()) p = QStringLiteral("none");
        const bool spfAligned  = !m_authMailFrom.isEmpty() && orgDomain(m_authMailFrom) == orgDomain(m_authFrom);
        const bool dkimAligned = !m_authDkim.isEmpty()     && orgDomain(m_authDkim)     == orgDomain(m_authFrom);
        QString verdict, info;
        if (m_authSpfResult == QStringLiteral("pass") && spfAligned) {
            verdict = QStringLiteral("pass");
            info = QStringLiteral("aligned via SPF");
        } else if (dkimAligned) {
            verdict = QStringLiteral("DKIM-dependent");
            info = QStringLiteral("DKIM d=%1 is aligned — passes IF the DKIM signature is valid (not verified here)").arg(m_authDkim);
        } else {
            verdict = QStringLiteral("fail");
            info = QStringLiteral("SPF=%1 aligned=%2, DKIM aligned=%3")
                   .arg(m_authSpfResult, spfAligned ? "yes" : "no", dkimAligned ? "yes" : "no");
        }
        emit dmarcResult(QStringLiteral("p=") + p, verdict, info);
    });
    l->lookup();
}

void GpgEngine::checkAuth(const QString &fromDomain, const QString &mailFromDomain,
                          const QString &originIp, const QString &dkimDomain)
{
    m_authFrom = fromDomain.toLower();
    m_authMailFrom = mailFromDomain.toLower();
    m_authDkim = dkimDomain.toLower();
    m_authSpfResult = QStringLiteral("none");

    const QString spfDom = !m_authMailFrom.isEmpty() ? m_authMailFrom : m_authFrom;
    if (!spfDom.isEmpty() && !originIp.isEmpty()) {
        m_spfIp = originIp;
        m_spfMatched = false;
        m_spfFinalized = false;
        m_spfTopQualifier = QStringLiteral("?");
        m_spfPending = 1;
        m_spfBudget = 20;
        spfFetchRecord(spfDom, true);
    } else {
        emit spfResult(QStringLiteral("none"), QStringLiteral("no sender domain/IP to check"));
        checkDmarc();
    }
}
