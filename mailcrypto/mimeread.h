#ifndef MIMEREAD_H
#define MIMEREAD_H

// Reading MIME: header fields, transfer encodings, charsets, and the text, HTML
// and attachments of a decrypted entity. Shared by the OpenPGP and the S/MIME
// engine; both once had their own copy, and each had bugs the other did not.

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTextCodec>
#include <QUrl>
#include <QVariantList>
#include <cstring>
#include "plaincache.h"


static inline QByteArray decodeQuotedPrintable(const QByteArray &in)
{
    QByteArray out;
    for (int i = 0; i < in.size(); ++i) {
        char c = in.at(i);
        if (c == '=') {                                                   // soft break
            if (i + 1 >= in.size()) break;
            if (in.at(i + 1) == '\n') { i += 1; continue; }
            if (in.at(i + 1) == '\r') { i += i + 2 < in.size() && in.at(i + 2) == '\n' ? 2 : 1; continue; }
        }
        if (c == '=' && i + 2 < in.size()) {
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
static inline QString unfoldHeaders(const QByteArray &header)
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
static inline QString headerValue(const QString &unfolded, const QString &name)
{
    for (const QString &line : unfolded.split('\n')) {
        int c = line.indexOf(':');
        if (c < 0) continue;
        if (line.left(c).trimmed().compare(name, Qt::CaseInsensitive) == 0)
            return line.mid(c + 1).trimmed();
    }
    return QString();
}

// Header block and content. Content that starts with the empty line has no header
// of its own, which the standard allows for a part.
static inline void splitEntity(const QByteArray &mime, QByteArray *header, QByteArray *body)
{
    header->clear();
    if (mime.startsWith("\r\n")) { *body = mime.mid(2); return; }
    if (mime.startsWith('\n')) { *body = mime.mid(1); return; }
    const int lf = mime.indexOf("\n\n");
    const int crlf = (lf < 0 ? mime : mime.left(lf)).indexOf("\r\n\r\n");
    const int sep = crlf >= 0 ? crlf : lf;
    if (sep < 0) { *header = mime; body->clear(); return; }
    *header = mime.left(sep);
    *body = mime.mid(sep + (crlf >= 0 ? 4 : 2));
}

// Bytes of a text part to text. Without a (known) charset: UTF-8 if it is valid
// UTF-8, else Latin-1 — a wrong guess there still leaves the text readable.
static inline QString decodeCharset(const QByteArray &bytes, const QByteArray &charset)
{
    // "us-ascii" is what programs write that did not look: with any other byte in
    // the text it says nothing.
    const QByteArray name = charset.toLower();
    QTextCodec *codec = name.isEmpty() || name == "us-ascii" || name == "ascii"
            ? nullptr : QTextCodec::codecForName(name);
    if (codec) return codec->toUnicode(bytes);
    QTextCodec::ConverterState state;
    const QString s = QTextCodec::codecForName("UTF-8")->toUnicode(bytes.constData(), bytes.size(), &state);
    return state.invalidChars > 0 || state.remainingChars > 0 ? QString::fromLatin1(bytes) : s;
}

// Extract a parameter (e.g. boundary, filename, name, charset) from a header
// value, handling quoted and unquoted forms. "" if absent.
// RFC 2047 encoded words ("=?utf-8?Q?...?=") appear wherever a header carries
// non-ASCII text — including an attachment's file name. Undecoded they reach
// the user as gibberish and, worse, become the name of a file written to disk.
// Adjacent encoded words are joined without the whitespace between them, as the
// standard requires.
static inline QString decodeEncodedWords(const QString &in)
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
        const bool shaped = q2 > 0 && q2 == q1 + 2;
        const int end = shaped ? in.indexOf(QStringLiteral("?="), q2 + 1) : -1;
        // No end from here on means none for any later beginning either.
        if (q1 < 0 || q2 < 0 || (shaped && end < 0)) { out += in.mid(pos); break; }
        if (!shaped) {                                    // not a well-formed word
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

// A parameter as the standard has it: between semicolons, and not inside the
// quotes of another one. Null if it is not there.
static inline QString headerParamStrict(const QString &unfolded, const QString &name, const QString &param)
{
    const QString val = headerValue(unfolded, name);
    int from = 0;
    bool quoted = false;
    for (int i = 0; i <= val.length(); ++i) {
        if (i < val.length()) {
            if (quoted && val[i] == '\\') { ++i; continue; }
            if (val[i] == '"') quoted = !quoted;
            if (quoted || val[i] != ';') continue;
        }
        const QString item = val.mid(from, i - from);
        from = i + 1;
        const int eq = item.indexOf('=');
        if (eq < 0 || item.left(eq).trimmed().compare(param, Qt::CaseInsensitive) != 0) continue;
        QString v = item.mid(eq + 1).trimmed();
        if (v.startsWith('"')) v = v.mid(1, v.length() > 1 && v.endsWith('"') ? v.length() - 2 : -1);
        return v.isNull() ? QStringLiteral("") : v;
    }
    return QString();
}

// RFC 2231: name*=charset'language'percent-encoded, and long values cut into
// name*0, name*1, … (each of them encoded or not). Null if neither is there.
static inline QString headerParamExtended(const QString &unfolded, const QString &name, const QString &param)
{
    if (!headerValue(unfolded, name).contains('*')) return QString();
    QByteArray bytes, charset;
    bool any = false;
    auto add = [&](const QString &v, bool encoded, bool first) {
        QByteArray raw = encoded ? v.toLatin1() : v.toUtf8();
        if (encoded && first && raw.count('\'') >= 2) {
            const int a = raw.indexOf('\'');
            charset = raw.left(a);
            raw = raw.mid(raw.indexOf('\'', a + 1) + 1);
        }
        bytes += encoded ? QByteArray::fromPercentEncoding(raw) : raw;
        any = true;
    };
    const QString whole = headerParamStrict(unfolded, name, param + QLatin1Char('*'));
    if (!whole.isNull()) {
        add(whole, true, true);
    } else {
        for (int i = 0; i < 100; ++i) {
            const QString key = param + QLatin1Char('*') + QString::number(i);
            QString v = headerParamStrict(unfolded, name, key);
            if (!v.isNull()) { add(v, false, i == 0); continue; }
            v = headerParamStrict(unfolded, name, key + QLatin1Char('*'));
            if (v.isNull()) break;
            add(v, true, i == 0);
        }
    }
    return any ? decodeCharset(bytes, charset) : QString();
}

static inline QString headerParam(const QString &unfolded, const QString &name, const QString &param)
{
    const QString val = headerValue(unfolded, name);
    if (val.isEmpty()) return QString();
    const QString extended = headerParamExtended(unfolded, name, param);
    if (!extended.isNull()) return extended;
    const QString strict = headerParamStrict(unfolded, name, param);
    if (!strict.isNull() && !strict.contains('"')) return decodeEncodedWords(strict);
    // Not written as it should be: take what can be found.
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
    bool marked = false;          // the sender calls it an attachment
};

// Size limits (anti memory-bomb DoS). A crafted message can't make us allocate
// unboundedly: oversized parts are skipped before decoding, and we stop once the
// running total / part count is reached. Tunable knobs — raise if you routinely
// receive bigger attachments.
static const qint64 kMaxPartBytes  = 64LL * 1024 * 1024;   // per part (encoded)
static const qint64 kMaxTotalBytes = 128LL * 1024 * 1024;  // all parts together
static const int    kMaxParts      = 256;                   // number of leaves
static const int    kMaxTextBytes  = 8 * 1024 * 1024;       // readable text body

// Rough text of an HTML-only part, for the plain view. One pass by hand, no
// regular expressions: the engine of the target systems recurses for every
// repetition of a group, and a few thousand line breaks in a row were enough to
// exhaust the stack and end the app.
static inline QString htmlEntity(const QString &name)
{
    static const QStringList latin = QStringLiteral(
        "nbsp iexcl cent pound curren yen brvbar sect uml copy ordf laquo not shy reg macr deg plusmn sup2 sup3 "
        "acute micro para middot cedil sup1 ordm raquo frac14 frac12 frac34 iquest Agrave Aacute Acirc Atilde Auml "
        "Aring AElig Ccedil Egrave Eacute Ecirc Euml Igrave Iacute Icirc Iuml ETH Ntilde Ograve Oacute Ocirc Otilde "
        "Ouml times Oslash Ugrave Uacute Ucirc Uuml Yacute THORN szlig agrave aacute acirc atilde auml aring aelig "
        "ccedil egrave eacute ecirc euml igrave iacute icirc iuml eth ntilde ograve oacute ocirc otilde ouml divide "
        "oslash ugrave uacute ucirc uuml yacute thorn yuml").split(QLatin1Char(' '));
    static const struct { const char *n; ushort c; } more[] = {
        { "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "euro", 0x20ac },
        { "ndash", 0x2013 }, { "mdash", 0x2014 }, { "hellip", 0x2026 }, { "bull", 0x2022 }, { "bdquo", 0x201e },
        { "ldquo", 0x201c }, { "rdquo", 0x201d }, { "lsquo", 0x2018 }, { "rsquo", 0x2019 }, { "sbquo", 0x201a },
        { "trade", 0x2122 }, { "OElig", 0x152 }, { "oelig", 0x153 }, { "Scaron", 0x160 }, { "scaron", 0x161 } };
    if (name == QLatin1String("shy") || name == QLatin1String("zwnj") || name == QLatin1String("zwj"))
        return QStringLiteral("");
    uint code = 0;
    if (name.startsWith(QLatin1Char('#'))) {
        const bool hex = name.length() > 1 && name.at(1).toLower() == QLatin1Char('x');
        bool ok = false;
        code = hex ? name.mid(2).toUInt(&ok, 16) : name.mid(1).toUInt(&ok, 10);
        if (!ok) return QString();
        if (code < 32 || code > 0x10ffff || (code >= 0xd800 && code < 0xe000)) return QStringLiteral(" ");
    } else {
        for (const auto &m : more) if (name == QLatin1String(m.n)) code = m.c;
        const int i = code ? -1 : latin.indexOf(name);
        if (i >= 0) code = 160 + uint(i);
    }
    if (!code) return QString();
    if (code == 160) code = ' ';
    return QString::fromUcs4(&code, 1);
}

static inline QString htmlAsText(const QString &s)
{
    static const QStringList brk = QStringLiteral("br /p /div /tr /li /h1 /h2 /h3 /h4 /h5 /h6 hr /blockquote")
                                       .split(QLatin1Char(' '));
    static const QStringList swallow = QStringLiteral("script style title").split(QLatin1Char(' '));
    QString out;
    out.reserve(s.size());
    auto put = [&out](QChar c) {
        if (c == QLatin1Char('\n')) {
            while (out.endsWith(QLatin1Char(' '))) out.chop(1);
            if (out.isEmpty() || out.endsWith(QLatin1String("\n\n"))) return;
        } else if (c.isSpace()) {
            if (out.isEmpty() || out.endsWith(QLatin1Char(' ')) || out.endsWith(QLatin1Char('\n'))) return;
            c = QLatin1Char(' ');
        }
        out.append(c);
    };
    QStringList neverClosed;
    bool noCommentEnd = false;
    int i = 0;
    while (i < s.size()) {
        const QChar c = s.at(i);
        if (c == QLatin1Char('&')) {
            const int semi = s.midRef(i, 12).indexOf(QLatin1Char(';'));
            const QString e = semi > 1 ? htmlEntity(s.mid(i + 1, semi - 1)) : QString();
            if (!e.isNull()) { for (const QChar x : e) put(x); i += semi + 1; continue; }
        }
        const QChar next = i + 1 < s.size() ? s.at(i + 1) : QChar();
        if (c != QLatin1Char('<') || !(next.isLetter() || next == QLatin1Char('/')
                                       || next == QLatin1Char('!') || next == QLatin1Char('?'))) {
            put(c);
            ++i;
            continue;
        }
        const bool comment = s.midRef(i, 4) == QLatin1String("<!--");
        int end = comment && !noCommentEnd ? s.indexOf(QLatin1String("-->"), i + 2) : -1;
        if (comment && end < 0) noCommentEnd = true;     // looked for only once
        if (end >= 0) { i = end + 3; continue; }
        end = s.indexOf(QLatin1Char('>'), i);
        if (end < 0) break;                              // cut off inside a tag
        int k = i + 1;
        if (s.at(k) == QLatin1Char('/')) ++k;
        while (k < end && s.at(k).isLetterOrNumber()) ++k;
        const QString tag = s.mid(i + 1, k - i - 1).toLower();
        i = end + 1;
        if (swallow.contains(tag) && !neverClosed.contains(tag)) {
            const int close = s.indexOf(QLatin1String("</") + tag, i, Qt::CaseInsensitive);
            const int gt = close < 0 ? -1 : s.indexOf(QLatin1Char('>'), close);
            if (gt >= 0) { i = gt + 1; continue; }
            // Code without an end is code to the end; a heading loses its tag only.
            if (tag == QLatin1String("script") || tag == QLatin1String("style")) break;
            neverClosed << tag;
        }
        if (brk.contains(tag)) put(QLatin1Char('\n'));
        else if (tag == QLatin1String("td") || tag == QLatin1String("th")) put(QLatin1Char(' '));
    }
    return out.trimmed();
}

struct MimeBudget { qint64 total = 0; int parts = 0; bool truncated = false; bool unlimited = false; };

// The parts between the boundary lines. A boundary line is the boundary and
// nothing else — one boundary may be the beginning of another. The line break
// before it belongs to it, not to the part. A part whose end is missing (a
// message cut off on its way) is still a part.
static inline QList<QByteArray> mimeChunks(const QByteArray &body, const QString &boundary)
{
    const QByteArray delim = "--" + boundary.toUtf8();
    QList<QByteArray> chunks;
    int start = -1;                                      // of the current part
    int pos = 0;
    auto add = [&](int to) {
        if (start < 0 || to <= start) return;
        if (to > start && body.at(to - 1) == '\n') --to;
        if (to > start && body.at(to - 1) == '\r') --to;
        chunks.append(body.mid(start, to - start));      // empty or not: parts are numbered
    };
    while (pos < body.size()) {
        int nl = body.indexOf('\n', pos);
        const int next = nl < 0 ? body.size() : nl + 1;
        if (nl < 0) nl = body.size();
        if (body.at(pos) == '-' && nl - pos >= delim.size()
                && memcmp(body.constData() + pos, delim.constData(), size_t(delim.size())) == 0) {
            const QByteArray rest = body.mid(pos + delim.size(), nl - pos - delim.size()).trimmed();
            if (rest.isEmpty() || rest == "--") {
                add(pos);
                start = next;
                if (!rest.isEmpty()) return chunks;      // closing line
            }
        }
        pos = next;
    }
    add(body.size());
    return chunks;
}

// Recursively walk a MIME tree, collecting readable text and every leaf that is
// not inline body text (attachments, images). Best-effort, defensive on depth
// AND size (budget) so a malicious or huge message cannot exhaust memory.
static inline void walkMime(const QByteArray &mime, QString *textOut,
                     QList<MimeAttachment> *atts, int depth, MimeBudget *budget)
{
    if (depth > 12) return;
    if (!budget->unlimited && (budget->parts >= kMaxParts || budget->total >= kMaxTotalBytes)) {
        budget->truncated = true;
        return;
    }
    QByteArray header, body;
    splitEntity(mime, &header, &body);

    const QString h = unfoldHeaders(header);
    const QString ctypeFull = headerValue(h, QStringLiteral("content-type"));
    const QString ctype = ctypeFull.section(';', 0, 0).trimmed().toLower();
    const QString cte = headerValue(h, QStringLiteral("content-transfer-encoding")).toLower();
    const QString cdisp = headerValue(h, QStringLiteral("content-disposition")).toLower();

    if (ctype.startsWith(QStringLiteral("multipart/"))) {
        QString bnd = headerParam(h, QStringLiteral("content-type"), QStringLiteral("boundary"));
        if (bnd.isEmpty()) return;
        const QList<QByteArray> chunks = mimeChunks(body, bnd);
        if (ctype == QStringLiteral("multipart/alternative")) {
            // One text said in several forms: the plain one, unless it is empty
            // (some senders put everything into the HTML). What hangs on any of
            // the forms is an attachment all the same and has to be listed.
            QString direct, any;
            QList<MimeAttachment> hidden;
            int found = 0;
            for (const QByteArray &ch : chunks) {
                QString t;
                QList<MimeAttachment> a;
                walkMime(ch, &t, &a, depth + 1, budget);
                QByteArray ch1, ch2;
                splitEntity(ch, &ch1, &ch2);
                const QString ct = headerValue(unfoldHeaders(ch1), QStringLiteral("content-type"))
                                       .section(';', 0, 0).trimmed().toLower();
                if (direct.isEmpty() && ct == QStringLiteral("text/plain") && !t.trimmed().isEmpty()) direct = t;
                if (any.isEmpty() && !t.trimmed().isEmpty()) any = t;
                // A nameless text form nobody asked for (a calendar entry, say) is
                // another way of saying the same, not a file.
                for (const MimeAttachment &x : a) {
                    if (ct.startsWith(QStringLiteral("text/")) && x.name.isEmpty() && !x.marked) hidden << x;
                    else { atts->append(x); ++found; }
                }
            }
            if (direct.isEmpty()) direct = any;
            if (direct.isEmpty() && found == 0) *atts += hidden;
            if (!direct.isEmpty()) {
                if (!textOut->isEmpty()) textOut->append(QStringLiteral("\n"));
                textOut->append(direct);
            }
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

    const QByteArray charset = headerParam(h, QStringLiteral("content-type"), QStringLiteral("charset"))
                                   .trimmed().toLatin1();

    if (!isAttachment && ctype == QStringLiteral("text/plain")) {
        if (budget->unlimited || textOut->size() < kMaxTextBytes) {
            if (!textOut->isEmpty()) textOut->append(QStringLiteral("\n"));
            textOut->append(decodeCharset(decoded, charset));
        } else budget->truncated = true;
    } else if (!isAttachment && ctype.isEmpty()) {
        // No content-type on a leaf: treat as plain text.
        if (budget->unlimited || textOut->size() < kMaxTextBytes) {
            if (!textOut->isEmpty()) textOut->append(QStringLiteral("\n"));
            textOut->append(decodeCharset(decoded, charset));
        } else budget->truncated = true;
    } else if (!isAttachment && ctype == QStringLiteral("text/html")) {
        // Which of several forms to read is settled above; here it is a part of
        // the text like any other (some senders cut the HTML at each attachment).
        if (budget->unlimited || textOut->size() < kMaxTextBytes) {
            if (!textOut->isEmpty()) textOut->append(QStringLiteral("\n"));
            textOut->append(htmlAsText(decodeCharset(decoded, charset)));
        } else budget->truncated = true;
    } else {
        // Attachment / inline image / any non-text leaf.
        MimeAttachment a;
        a.mimeType = ctype.isEmpty() ? QStringLiteral("application/octet-stream") : ctype;
        a.name = filename;
        a.data = decoded;
        a.marked = cdisp.contains(QStringLiteral("attachment"));
        a.inlineImage = cdisp.contains(QStringLiteral("inline")) && a.mimeType.startsWith(QStringLiteral("image/"));
        atts->append(a);
    }
}

// The HTML body of a decrypted MIME entity: every text/html leaf that is
// not an attachment, in order, decoded per its transfer encoding and charset. walkMime
// keeps the plain alternative for reading; this is what the "simple HTML" view
// shows, so a decrypted mail gets the same choice as an unencrypted one.
static inline QString htmlBodyOf(const QByteArray &mime, int depth, bool unlimited)
{
    if (depth > 12) return QString();
    QByteArray header, body;
    splitEntity(mime, &header, &body);
    const QString h = unfoldHeaders(header);
    const QString ctype = headerValue(h, QStringLiteral("content-type")).section(';', 0, 0).trimmed().toLower();

    if (ctype.startsWith(QStringLiteral("multipart/"))) {
        const QString bnd = headerParam(h, QStringLiteral("content-type"), QStringLiteral("boundary"));
        if (bnd.isEmpty()) return QString();
        // One of several forms, or the pieces of one text in order.
        const bool oneOf = ctype == QStringLiteral("multipart/alternative");
        QString all;
        for (const QByteArray &ch : mimeChunks(body, bnd)) {
            const QString found = htmlBodyOf(ch, depth + 1, unlimited);
            if (found.trimmed().isEmpty()) continue;
            if (oneOf) return found;
            all += all.isEmpty() ? found : QStringLiteral("<br>") + found;
        }
        return all;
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
    return decodeCharset(decoded, charset);
}

// Content without any header block is not a MIME entity but bare text; cutting it
// at the first empty line would swallow its first paragraph.
static inline bool looksLikeEntity(const QByteArray &mime)
{
    int sep = mime.indexOf("\r\n\r\n");
    if (sep < 0) sep = mime.indexOf("\n\n");
    if (sep < 0) return false;
    return mime.left(sep).toLower().startsWith("content-")
        || !headerValue(unfoldHeaders(mime.left(sep)), QStringLiteral("content-type")).isEmpty()
        || !headerValue(unfoldHeaders(mime.left(sep)), QStringLiteral("mime-version")).isEmpty();
}

// What the reader shows of a decrypted entity: its text, and its attachments.
static inline QString readMime(const QByteArray &mime, QList<MimeAttachment> *atts, MimeBudget *budget)
{
    if (!looksLikeEntity(mime)) {
        if (!budget->unlimited && mime.size() > kMaxTextBytes) budget->truncated = true;
        return decodeCharset(budget->unlimited ? mime : mime.left(kMaxTextBytes), QByteArray()).trimmed();
    }
    QString text;
    walkMime(mime, &text, atts, 0, budget);
    return text.trimmed();
}

// The decrypted content as a part another message can carry. Bare text needs a
// header of its own, or its first paragraph would be read as one.
static inline QByteArray asEntity(const QByteArray &content)
{
    if (looksLikeEntity(content)) return content;
    QTextCodec::ConverterState state;
    QTextCodec::codecForName("UTF-8")->toUnicode(content.constData(), content.size(), &state);
    const bool utf8 = state.invalidChars == 0 && state.remainingChars == 0;
    return QByteArray("Content-Type: text/plain; charset=") + (utf8 ? "utf-8" : "iso-8859-1")
           + "\r\nContent-Transfer-Encoding: 8bit\r\n\r\n" + content;
}

// A file name for an attachment: no path, never empty, and short enough for the
// file system whatever the sender wrote.
static inline QString attachmentName(const QString &name, int idx, const QString &mimeType)
{
    QString n = name;
    n.replace('/', '_').replace('\\', '_');
    n.remove(QChar(0));
    if (n.trimmed().isEmpty() || n == QLatin1String(".") || n == QLatin1String("..")) {
        QString ext = mimeType.section('/', 1, 1);
        if (ext.isEmpty()) ext = QStringLiteral("bin");
        n = QStringLiteral("attachment-%1.%2").arg(idx).arg(ext.left(40));
        n.replace('/', '_');
    }
    const int dot = n.lastIndexOf('.');
    const QString ext = dot > 0 && n.length() - dot <= 12 ? n.mid(dot) : QString();
    QString stem = n.left(n.length() - ext.length());
    while ((stem + ext).toUtf8().size() > 200) stem.chop(stem.at(stem.length() - 1).isLowSurrogate() ? 2 : 1);
    return stem + ext;
}

// Attachments into the directory made for this message, as the list the pages
// work with. *missing counts what could not be written: a file that is simply
// not listed would never be missed.
static inline QVariantList storeAttachments(const QList<MimeAttachment> &atts, const QString &dir, int *missing)
{
    QVariantList list;
    for (int i = 0; i < atts.size(); ++i) {
        const MimeAttachment &a = atts.at(i);
        const QString path = dir.isEmpty() || i >= kMaxParts ? QString()
                : plainCacheUnique(dir, attachmentName(a.name, i, a.mimeType));
        if (path.isEmpty() || !plainCacheWrite(path, a.data)) { ++(*missing); continue; }
        QVariantMap m;
        m[QStringLiteral("name")] = QFileInfo(path).fileName();
        m[QStringLiteral("mimeType")] = a.mimeType;
        m[QStringLiteral("path")] = path;
        m[QStringLiteral("url")] = QUrl::fromLocalFile(path).toString();
        m[QStringLiteral("isImage")] = a.mimeType.startsWith(QStringLiteral("image/"));
        m[QStringLiteral("size")] = a.data.size();
        list.append(m);
    }
    return list;
}

#endif
