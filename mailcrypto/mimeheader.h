#ifndef MIMEHEADER_H
#define MIMEHEADER_H

#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QVariant>

// Attachment names and media types come from files and from other programs
// (a file name, the system's share sheet). Written into a MIME header, a CR or
// LF would start a header of someone else's choosing — inside a message the
// user then signs — and a quote would end the parameter early.
static inline QByteArray mimeSafeName(const QByteArray &in)
{
    QByteArray out;
    out.reserve(in.size());
    for (const char c : in) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7f || c == '"' || c == '\\') continue;
        out += c;
    }
    out = out.trimmed();
    return out.isEmpty() ? QByteArray("attachment") : out;
}

static inline QByteArray mimeSafeType(const QByteArray &in)
{
    static const QRegularExpression re(
        QStringLiteral("^[A-Za-z0-9!#$&^_.+-]+/[A-Za-z0-9!#$&^_.+-]+$"));
    const QString t = QString::fromLatin1(in).trimmed();
    return re.match(t).hasMatch() ? t.toLatin1() : QByteArray("application/octet-stream");
}

// One line of a header field. Subjects and names can come out of somebody
// else's message; a line break in them would start a header of their choosing,
// such as a Bcc.
static inline QByteArray mimeHeaderText(const QString &in)
{
    QString out;
    out.reserve(in.size());
    for (const QChar c : in) {
        const ushort u = c.unicode();
        const bool brk = u < 0x20 || u == 0x7f || u == 0x85 || u == 0x2028 || u == 0x2029;
        out += brk ? QChar(QLatin1Char(' ')) : c;
    }
    return out.trimmed().toUtf8();
}
static inline QByteArray mimeHeaderText(const QStringList &in)
{
    return mimeHeaderText(in.join(QStringLiteral(", ")));
}

// Append the attachments of a mail to a multipart body, base64 wrapped at 76. A
// forwarded message ("entity") travels as a part of its own, exactly as it was:
// the file holds a complete MIME entity, only line ends are made CRLF, as on
// the wire anyway. Returns false, naming the file, when one cannot be read —
// a mail must not go out without something its writer sees in it.
static inline bool appendAttachments(QByteArray *m, const QByteArray &boundary,
                                     const QVariantList &attachments, QString *unreadable)
{
    for (const QVariant &v : attachments) {
        const QVariantMap a = v.toMap();
        QString path = a.value(QStringLiteral("path")).toString();
        if (path.isEmpty()) path = a.value(QStringLiteral("url")).toString();
        if (path.startsWith(QStringLiteral("file://"))) path = path.mid(7);
        QByteArray name = a.value(QStringLiteral("name")).toString().toUtf8();
        if (name.isEmpty()) name = QFileInfo(path).fileName().toUtf8();
        name = mimeSafeName(name);
        const bool entity = a.value(QStringLiteral("entity")).toBool();

        QFile f(path);
        QByteArray data;
        bool ok = QFileInfo(path).isFile() && f.open(QIODevice::ReadOnly);
        if (ok) {
            data = f.readAll();
            ok = f.error() == QFile::NoError && data.size() == f.size() && !(entity && data.isEmpty());
        }
        if (!ok) {
            if (unreadable) *unreadable = QString::fromUtf8(name);
            return false;
        }
        *m += "--" + boundary + "\r\n";
        if (entity) {
            data.replace("\r\n", "\n");
            data.replace('\n', "\r\n");
            *m += data;
            if (!m->endsWith("\r\n")) *m += "\r\n";
            continue;
        }
        *m += "Content-Type: " + mimeSafeType(a.value(QStringLiteral("mimeType")).toString().toUtf8())
              + "; name=\"" + name + "\"\r\n";
        *m += "Content-Transfer-Encoding: base64\r\n";
        *m += "Content-Disposition: attachment; filename=\"" + name + "\"\r\n\r\n";
        const QByteArray b64 = data.toBase64();
        for (int i = 0; i < b64.size(); i += 76) { *m += b64.mid(i, 76); *m += "\r\n"; }
    }
    return true;
}

#endif
