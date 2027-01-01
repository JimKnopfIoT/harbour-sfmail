#ifndef SFMAIL_ICALENDAR_H
#define SFMAIL_ICALENDAR_H

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QLocale>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QTimeZone>
#include <QVariantList>
#include <QVariantMap>

// Just enough iCalendar (RFC 5545) to show an invitation that came by mail, and
// enough iTIP (RFC 5546) to answer it. Everything in here was written by a
// stranger: values are shown as plain text, and what goes back out is either
// copied line by line from the invitation or built here — never pasted together
// from text that could carry a line break.

namespace ICal {

struct Line {
    QByteArray raw;          // the unfolded line as it came, without line end
    QByteArray name;         // upper case
    QList<QPair<QByteArray, QByteArray> > params;   // name upper case, value unquoted
    QByteArray value;

    QByteArray param(const char *n) const
    {
        for (const auto &p : params) if (p.first == n) return p.second;
        return QByteArray();
    }
};

struct Event {
    QList<Line> lines;       // the event's own properties, not those of its alarms
    const Line *find(const char *n) const
    {
        for (const Line &l : lines) if (l.name == n) return &l;
        return nullptr;
    }
};

struct Calendar {
    QByteArray method;             // upper case, "" if none
    QList<Event> events;
    QList<QByteArray> timezones;   // complete VTIMEZONE blocks, CRLF line ends
    bool valid = false;
};

// Folding may cut a line in the middle of a UTF-8 character, so it is undone on
// the bytes. A stray CR inside a line is dropped: written back out it would
// start a line of its own.
static inline QList<QByteArray> unfold(const QByteArray &data)
{
    QList<QByteArray> out;
    for (QByteArray l : data.split('\n')) {
        l.replace('\r', "");
        if (!l.isEmpty() && (l.at(0) == ' ' || l.at(0) == '\t') && !out.isEmpty())
            out.last() += l.mid(1);
        else if (!l.isEmpty())
            out.append(l);
    }
    return out;
}

static inline Line parseLine(const QByteArray &raw)
{
    Line l;
    l.raw = raw;
    QList<QByteArray> pieces;
    QByteArray cur;
    bool quoted = false;
    int i = 0;
    for (; i < raw.size(); ++i) {
        const char c = raw.at(i);
        if (c == '"') { quoted = !quoted; cur += c; continue; }
        if (!quoted && c == ':') break;
        if (!quoted && c == ';') { pieces.append(cur); cur.clear(); continue; }
        cur += c;
    }
    pieces.append(cur);
    l.name = pieces.takeFirst().trimmed().toUpper();
    l.value = i < raw.size() ? raw.mid(i + 1) : QByteArray();
    for (const QByteArray &p : pieces) {
        const int eq = p.indexOf('=');
        if (eq <= 0) continue;
        QByteArray v = p.mid(eq + 1).trimmed();
        if (v.size() >= 2 && v.startsWith('"') && v.endsWith('"')) v = v.mid(1, v.size() - 2);
        l.params.append(qMakePair(p.left(eq).trimmed().toUpper(), v));
    }
    return l;
}

static inline Calendar parse(const QByteArray &utf8)
{
    Calendar cal;
    QList<QByteArray> stack;
    QByteArray tz;
    Event ev;
    for (const QByteArray &raw : unfold(utf8)) {
        const Line l = parseLine(raw);
        const QByteArray what = l.value.trimmed().toUpper();
        if (l.name == "BEGIN") {
            stack.append(what);
            if (what == "VCALENDAR") cal.valid = true;
            if (stack.size() == 2 && what == "VEVENT") ev = Event();
            if (stack.size() == 2 && what == "VTIMEZONE") tz.clear();
        }
        if (stack.size() >= 2 && stack.at(1) == "VTIMEZONE") tz += raw + "\r\n";
        if (l.name == "END") {
            if (stack.isEmpty() || stack.last() != what) { cal.valid = false; return cal; }
            if (stack.size() == 2 && what == "VEVENT") cal.events.append(ev);
            if (stack.size() == 2 && what == "VTIMEZONE") cal.timezones.append(tz);
            stack.removeLast();
            continue;
        }
        if (l.name == "BEGIN") continue;
        if (stack.size() == 1 && l.name == "METHOD") cal.method = what;
        if (stack.size() == 2 && stack.last() == "VEVENT") ev.lines.append(l);
    }
    return cal;
}

// The event an answer is about: the series itself if it is in the file,
// otherwise the single occurrence the invitation names.
static inline const Event *mainEvent(const Calendar &cal)
{
    for (const Event &e : cal.events) if (!e.find("RECURRENCE-ID")) return &e;
    return cal.events.isEmpty() ? nullptr : &cal.events.first();
}

static inline QString text(const Line *l)
{
    if (!l) return QString();
    const QString in = QString::fromUtf8(l->value);
    QString out;
    for (int i = 0; i < in.size(); ++i) {
        if (in.at(i) == QLatin1Char('\\') && i + 1 < in.size()) {
            const QChar n = in.at(++i);
            out += (n == QLatin1Char('n') || n == QLatin1Char('N')) ? QChar(QLatin1Char('\n')) : n;
        } else out += in.at(i);
    }
    return out.trimmed();
}

// A calendar user as a bare mail address, "" when it is not a usable one. An
// answer is sent to what this returns, hence the narrow pattern.
static inline QString address(const Line &l)
{
    static const QRegularExpression re(QStringLiteral("^[^\\s<>\",;:\\x00-\\x1f\\x7f]+@[^\\s<>\",;:@\\x00-\\x1f\\x7f]+$"));
    QString v = QString::fromUtf8(l.value).trimmed();
    if (v.startsWith(QStringLiteral("mailto:"), Qt::CaseInsensitive)) v = v.mid(7).trimmed();
    if (re.match(v).hasMatch()) return v;
    v = QString::fromUtf8(l.param("EMAIL")).trimmed();
    return re.match(v).hasMatch() ? v : QString();
}

// Zone names come in three kinds: the standard ones, those of another system
// ("W. Europe Standard Time"), and standard ones with a vendor's path in front.
static inline QTimeZone zone(const QByteArray &tzid)
{
    if (tzid.isEmpty()) return QTimeZone();
    if (QTimeZone::isTimeZoneIdAvailable(tzid)) return QTimeZone(tzid);
    const QByteArray iana = QTimeZone::windowsIdToDefaultIanaId(tzid);
    if (!iana.isEmpty() && QTimeZone::isTimeZoneIdAvailable(iana)) return QTimeZone(iana);
    const QList<QByteArray> p = tzid.split('/');
    for (int n = 3; n >= 2; --n) {
        if (p.size() <= n) continue;
        QByteArray tail = p.at(p.size() - n);
        for (int i = p.size() - n + 1; i < p.size(); ++i) tail += '/' + p.at(i);
        if (QTimeZone::isTimeZoneIdAvailable(tail)) return QTimeZone(tail);
    }
    return QTimeZone();
}

struct When {
    QDateTime at;            // local time of this device
    bool allDay = false;
    QString foreignZone;     // set when the zone is unknown: `at` is then THEIR wall time
};

static inline When when(const Line *l)
{
    When w;
    if (!l) return w;
    const QString v = QString::fromLatin1(l->value).trimmed();
    const QDate d = QDate::fromString(v.left(8), QStringLiteral("yyyyMMdd"));
    if (!d.isValid()) return w;
    if (v.size() == 8 || l->param("VALUE").toUpper() == "DATE") {
        w.allDay = true;
        w.at = QDateTime(d, QTime(0, 0));
        return w;
    }
    const QTime t = QTime::fromString(v.mid(9, 6), QStringLiteral("HHmmss"));
    if (!t.isValid()) return w;
    if (v.endsWith(QLatin1Char('Z'))) {
        w.at = QDateTime(d, t, Qt::UTC).toLocalTime();
        return w;
    }
    const QByteArray tzid = l->param("TZID");
    if (!tzid.isEmpty()) {
        const QTimeZone z = zone(tzid);
        if (z.isValid()) { w.at = QDateTime(d, t, z).toLocalTime(); return w; }
        w.foreignZone = QString::fromUtf8(tzid);
    }
    w.at = QDateTime(d, t);
    return w;
}

static inline QDateTime plusDuration(const QDateTime &from, const QByteArray &dur)
{
    static const QRegularExpression re(QStringLiteral(
        "^\\+?P(?:(\\d{1,4})W)?(?:(\\d{1,5})D)?(?:T(?:(\\d{1,5})H)?(?:(\\d{1,6})M)?(?:(\\d{1,7})S)?)?$"));
    const QRegularExpressionMatch m = re.match(QString::fromLatin1(dur).trimmed().toUpper());
    if (!m.hasMatch()) return QDateTime();
    const qint64 days = m.captured(1).toLongLong() * 7 + m.captured(2).toLongLong();
    const qint64 secs = m.captured(3).toLongLong() * 3600 + m.captured(4).toLongLong() * 60
                        + m.captured(5).toLongLong();
    return from.addDays(days).addSecs(secs);
}

// What the message page shows.
static inline QVariantMap describe(const Calendar &cal)
{
    QVariantMap out;
    const Event *e = mainEvent(cal);
    if (!cal.valid || !e) return out;
    out[QStringLiteral("method")] = QString::fromLatin1(cal.method);
    out[QStringLiteral("uid")] = text(e->find("UID"));
    out[QStringLiteral("summary")] = text(e->find("SUMMARY")).simplified();
    out[QStringLiteral("location")] = text(e->find("LOCATION")).simplified();
    out[QStringLiteral("description")] = text(e->find("DESCRIPTION")).left(20000);
    out[QStringLiteral("recurring")] = e->find("RRULE") || e->find("RDATE");
    out[QStringLiteral("occurrence")] = e->find("RECURRENCE-ID") != nullptr;

    const Line *org = e->find("ORGANIZER");
    out[QStringLiteral("organizer")] = org ? address(*org) : QString();
    out[QStringLiteral("organizerName")] = org ? QString::fromUtf8(org->param("CN")).simplified() : QString();

    const When s = when(e->find("DTSTART"));
    if (s.at.isValid()) {
        QDateTime end;
        if (const Line *de = e->find("DTEND")) end = when(de).at;
        else if (const Line *du = e->find("DURATION")) end = plusDuration(s.at, du->value);
        if (!end.isValid() || end < s.at) end = s.allDay ? s.at.addDays(1) : s.at;
        // The end of an all-day event is the first day after it.
        if (s.allDay && end > s.at) end = end.addDays(-1);
        out[QStringLiteral("start")] = s.at;
        out[QStringLiteral("end")] = end;
        out[QStringLiteral("allDay")] = s.allDay;
        out[QStringLiteral("foreignZone")] = s.foreignZone;
    }
    QVariantList att;
    for (const Line &l : e->lines) {
        if (l.name != "ATTENDEE") continue;
        const QString a = address(l);
        if (a.isEmpty()) continue;
        QVariantMap m;
        m[QStringLiteral("address")] = a.toLower();
        m[QStringLiteral("partstat")] = QString::fromLatin1(l.param("PARTSTAT")).toUpper();
        att << m;
        if (att.size() >= 1000) break;
    }
    out[QStringLiteral("attendees")] = att;
    return out;
}

// Lines longer than 75 bytes are folded, never inside a UTF-8 character.
static inline QByteArray fold(const QByteArray &line)
{
    QByteArray out;
    int pos = 0, room = 75;
    while (line.size() - pos > room) {
        int cut = pos + room;
        while (cut > pos + 1 && (static_cast<unsigned char>(line.at(cut)) & 0xC0) == 0x80) --cut;
        out += line.mid(pos, cut - pos) + "\r\n ";
        pos = cut;
        room = 74;
    }
    return out + line.mid(pos) + "\r\n";
}

// The answer to an invitation (iTIP REPLY) for one attendee. `partstat` must be
// ACCEPTED, TENTATIVE or DECLINED. For an invitation that came encrypted,
// `discreet` leaves out title, place and time: the organizer's calendar finds
// the event by its UID, and nobody on the way learns more than that.
static inline QByteArray reply(const Calendar &cal, const QString &attendee,
                               const QByteArray &partstat, bool discreet, const QDateTime &now)
{
    const Event *e = mainEvent(cal);
    if (!cal.valid || !e) return QByteArray();
    if (partstat != "ACCEPTED" && partstat != "TENTATIVE" && partstat != "DECLINED") return QByteArray();
    const Line *uid = e->find("UID");
    const Line *org = e->find("ORGANIZER");
    Line me;
    me.value = attendee.toUtf8();
    const QString addr = address(me);
    if (!uid || !org || addr.isEmpty()) return QByteArray();

    QByteArray o = "BEGIN:VCALENDAR\r\nPRODID:-//SF-Mail//Invitation reply//EN\r\nVERSION:2.0\r\nMETHOD:REPLY\r\n";
    bool zoned = false;
    QByteArray body;
    static const char *const kept[] = { "DTSTART", "DTEND", "DURATION", "SUMMARY", "LOCATION" };
    if (!discreet) {
        for (const char *n : kept) {
            const Line *l = e->find(n);
            if (!l) continue;
            body += fold(l->raw);
            if (!l->param("TZID").isEmpty()) zoned = true;
        }
    }
    // Which occurrence is meant has to be said in any case.
    if (const Line *r = e->find("RECURRENCE-ID")) {
        body += fold(r->raw);
        if (!r->param("TZID").isEmpty()) zoned = true;
    }
    if (zoned)
        for (const QByteArray &tz : cal.timezones)
            for (const QByteArray &l : tz.split('\n'))
                if (!l.trimmed().isEmpty()) o += fold(l.endsWith('\r') ? l.left(l.size() - 1) : l);
    o += "BEGIN:VEVENT\r\n";
    o += fold(uid->raw);
    o += "DTSTAMP:" + QLocale::c().toString(now.toUTC(), QStringLiteral("yyyyMMdd'T'HHmmss'Z'")).toLatin1() + "\r\n";
    if (const Line *seq = e->find("SEQUENCE")) o += fold(seq->raw);
    o += fold(org->raw);
    o += fold("ATTENDEE;PARTSTAT=" + partstat + ":mailto:" + addr.toUtf8());
    o += body;
    o += "END:VEVENT\r\nEND:VCALENDAR\r\n";
    return o;
}

} // namespace ICal

#endif
