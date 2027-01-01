#ifndef PLAINCACHE_H
#define PLAINCACHE_H

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>
#include <QUuid>

// Decrypted content on disk. Whatever has to exist as a file (an attachment to
// open, an original to forward) gets a directory of its own per operation,
// under a name that is never used twice. One shared directory that every
// decrypt emptied and refilled with the same names meant that a path held by an
// open page or composer could suddenly be another message's plaintext.
//
// A directory lives as long as the page that asked for it (plainCacheDrop), at
// the latest until the session ends (plainCacheClear; the forced-end path in
// main.cpp does the same).

static inline QString plainCacheBase(bool smime)
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + (smime ? QStringLiteral("/smime-decrypted") : QStringLiteral("/decrypted"));
}

// A new, empty, owner-only directory; "" when it cannot be made.
static inline QString plainCacheNew(const QString &base)
{
    const QString dir = base + QLatin1Char('/')
            + QString::fromLatin1(QUuid::createUuid().toRfc4122().toHex());
    if (!QDir().mkpath(dir)) return QString();
    QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return dir;
}

// The name, or a numbered variant if two parts of one message share it.
static inline QString plainCacheUnique(const QString &dir, const QString &name)
{
    QString path = dir + QLatin1Char('/') + name;
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    const QString stem = dot > 0 ? name.left(dot) : name;
    const QString ext = dot > 0 ? name.mid(dot) : QString();
    for (int n = 1; QFileInfo::exists(path); ++n)
        path = dir + QLatin1Char('/') + stem + QStringLiteral("-%1").arg(n) + ext;
    return path;
}

// 0600, complete or not there at all.
static inline bool plainCacheWrite(const QString &path, const QByteArray &data)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    const bool ok = f.write(data) == data.size() && f.flush();
    f.close();
    if (!ok) QFile::remove(path);
    return ok;
}

// Remove the directory a cached file lies in. Only ever a direct child of one
// of the two caches, whatever path is passed.
static inline bool plainCacheDrop(const QString &file)
{
    QString p = file;
    if (p.startsWith(QStringLiteral("file://"))) p = p.mid(7);
    if (p.isEmpty()) return false;
    const QString dir = QFileInfo(p).absolutePath();
    const QString parent = QFileInfo(dir).absolutePath();
    if (parent != QFileInfo(plainCacheBase(false)).absoluteFilePath()
            && parent != QFileInfo(plainCacheBase(true)).absoluteFilePath()) return false;
    return QDir(dir).removeRecursively();
}

static inline int plainCacheClear(const QString &base)
{
    int n = 0;
    QDir d(base);
    if (!d.exists()) return 0;
    for (const QFileInfo &i : d.entryInfoList(QDir::Dirs | QDir::Files | QDir::Hidden
                                              | QDir::System | QDir::NoDotAndDotDot)) {
        const bool ok = i.isDir() && !i.isSymLink() ? QDir(i.absoluteFilePath()).removeRecursively()
                                                    : QFile::remove(i.absoluteFilePath());
        if (ok) ++n;
    }
    return n;
}

#endif
