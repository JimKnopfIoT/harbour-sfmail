.pragma library

// HTML of a stranger's mail, made safe to show. Not by looking for what is
// dangerous — a renderer always knows one more spelling of it — but the other
// way round: the text is cut into tags and text, and only tags, attributes and
// styles named here are written out again. Everything else is dropped or
// escaped. Colours, sizes and widths are left out on purpose: they are laid
// out for white paper and a wide window, this is neither.

var KEEP = " p div span br hr b strong i em u s strike del ins sub sup small big ul ol li dl dt dd"
         + " blockquote pre code tt a h1 h2 h3 h4 h5 h6 center img "
// Gone together with what is between them.
var SWALLOW = " script style title iframe object svg math template select textarea "
var BREAK = " br p div tr li h1 h2 h3 h4 h5 h6 blockquote pre dt dd hr ul ol table "
var STYLES = {
    "font-weight": /^(?:bold|bolder|normal|[1-9]00)$/,
    "font-style": /^(?:italic|oblique|normal)$/,
    "text-decoration": /^(?:underline|line-through|none)$/,
    "text-align": /^(?:left|right|center|justify)$/,
    "display": /^none$/
}

function _has(list, name) { return list.indexOf(" " + name + " ") >= 0 }

function _space(c) { return c === 32 || (c >= 9 && c <= 13) }

// Cuts html into onText(text) and onTag(name, closing, attributes). Character by
// character: a pattern that can match the same blanks in two ways needs minutes
// for a few thousand of them, and a mail is enough to send them.
function _walk(html, onText, onTag) {
    var s = "" + html, len = s.length
    var pos = 0
    var neverClosed = {}, missing = {}
    // Like indexOf, but what is not there is looked for only once.
    function find(what, from) {
        if (missing[what]) return -1
        var i = s.indexOf(what, from)
        if (i < 0) missing[what] = true
        return i
    }
    var bang = -2                                  // the next "--!>", looked up when needed
    while (pos < len) {
        var lt = s.indexOf("<", pos)
        if (lt < 0) { onText(s.substring(pos)); return }
        if (lt > pos) onText(s.substring(pos, lt))
        var next = s.charAt(lt + 1)
        if (next === "!" || next === "?") {
            if (s.substr(lt, 4) !== "<!--") {
                var gt = find(">", lt + 2)
                if (gt < 0) return
                pos = gt + 1
                continue
            }
            // "<!-->" is a complete comment, and "--!>" ends one as well.
            var end = find("-->", lt + 2)
            if (bang !== -1 && bang < lt + 4) bang = s.indexOf("--!>", lt + 4)
            if (end < 0 && bang < 0) return
            pos = end < 0 || (bang >= 0 && bang < end) ? bang + 4 : end + 3
            continue
        }
        var closing = next === "/"
        var p = lt + (closing ? 2 : 1)
        if (!/[a-z]/i.test(s.charAt(p))) { onText("<"); pos = lt + 1; continue }
        var start = p, c
        while (p < len && !_space(c = s.charCodeAt(p)) && c !== 47 && c !== 62) ++p
        var name = s.substring(start, p).toLowerCase()
        var attrs = {}
        while (p < len) {
            c = s.charCodeAt(p)
            if (_space(c) || c === 47) { ++p; continue }
            if (c === 62) break
            start = p++                            // a name may begin with "="
            while (p < len && !_space(c = s.charCodeAt(p)) && c !== 47 && c !== 62 && c !== 61) ++p
            var key = s.substring(start, p).toLowerCase(), val = ""
            while (p < len && _space(s.charCodeAt(p))) ++p
            if (s.charCodeAt(p) === 61) {
                ++p
                while (p < len && _space(s.charCodeAt(p))) ++p
                var q = s.charAt(p)
                var close = q === "\"" || q === "'" ? find(q, p + 1) : -1
                if (close >= 0) { val = s.substring(p + 1, close); p = close + 1 }
                else {
                    start = p
                    while (p < len && !_space(c = s.charCodeAt(p)) && c !== 62) ++p
                    val = s.substring(start, p)
                }
            }
            // Said twice: contradictory, so neither counts.
            attrs[key] = attrs.hasOwnProperty(key) ? null : val
        }
        if (p >= len) return                       // cut off in the middle of a tag
        pos = p + 1
        if (_has(SWALLOW, name)) {
            if (closing || neverClosed[name]) continue
            var closeRe = new RegExp("</" + name + "(?=[\\s/>])", "gi")
            closeRe.lastIndex = pos
            var done = closeRe.exec(s) ? find(">", closeRe.lastIndex) : -1
            if (done >= 0) { pos = done + 1; continue }
            neverClosed[name] = true
            // Code without an end is code to the end; anything else loses its tag only.
            if (name === "script" || name === "style") return
            continue
        }
        onTag(name, closing, attrs)
    }
}

function _escape(t) {
    return t.replace(/&(?!(?:#\d{1,7}|#x[0-9a-f]{1,6}|[a-z][a-z0-9]{1,30});)/gi, "&amp;")
            .replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;")
}

function _style(value) {
    var out = []
    var parts = ("" + value).toLowerCase().split(";")
    for (var i = 0; i < parts.length && i < 100; ++i) {
        var c = parts[i].indexOf(":")
        if (c < 0) continue
        var k = parts[i].substring(0, c).trim()
        var v = parts[i].substring(c + 1).replace(/!\s*important/, "").trim()
        if (STYLES.hasOwnProperty(k) && STYLES[k].test(v)) out.push(k + ":" + v)
    }
    return out.join(";")
}

function _link(attrs) {
    // Blanks in an address are wrong but common; a browser corrects them too.
    var h = attrs.href ? ("" + attrs.href).trim().replace(/[\t\r\n]+/g, "").replace(/ /g, "%20") : ""
    return /^(?:https?:\/\/|mailto:|tel:)[^\s\x00-\x1f]+$/i.test(h) ? h : ""
}

// Rich text that loads nothing: the only pictures are the ones the message
// itself carries inline.
function clean(html) {
    var out = [], blank = []                // blank[i]: out[i] shows nothing
    function put(t, isBlank) {
        if (isBlank && out.length && blank[out.length - 1] && out[out.length - 1] !== "<br>") return
        out.push(t); blank.push(isBlank)
    }
    // No more than one empty line: the pictures and tables taken out leave many.
    function lineBreak() {
        for (var i = out.length - 1, n = 0; i >= 0 && blank[i]; --i)
            if (out[i] === "<br>" && ++n === 2) return
        out.push("<br>"); blank.push(true)
    }
    // A block with nothing in it goes: removed pictures leave those behind too.
    function closeTag(name) {
        for (var i = out.length - 1; i >= 0 && blank[i]; --i) {}
        if (i >= 0 && (name === "p" || name === "div" || name === "span")
                && out[i].charAt(0) === "<" && out[i].substr(1, name.length) === name
                && /[ >]/.test(out[i].charAt(name.length + 1))) {
            var had = i < out.length - 1
            out.length = i; blank.length = i
            // What stood on either side must not grow together.
            if (name === "span") { if (had) put(" ", true) }
            else if (i > 0 && !blank[i - 1] && out[i - 1].charAt(0) !== "<") lineBreak()
            return
        }
        put("</" + name + ">", false)
    }
    _walk(html, function(t) {
        put(_escape(t), t.replace(/&nbsp;/g, "").trim() === "")
    }, function(name, closing, attrs) {
        // Tables are layout in mail and squeeze to one letter per line on a
        // narrow screen: rows become lines, cells spaces.
        if (name === "tr") { if (closing) put(" ", true); else lineBreak(); return }
        if (name === "td" || name === "th") { put(" ", true); return }
        if (!_has(KEEP, name)) return
        if (closing) { if (name !== "br" && name !== "hr" && name !== "img") closeTag(name); return }
        if (name === "br") { lineBreak(); return }
        if (name === "img") {
            var src = ("" + (attrs.src || "")).trim()
            if (/^data:image\/(?:png|jpe?g|gif|bmp|webp);base64,[a-z0-9+\/=\s]+$/i.test(src))
                put("<img src=\"" + src.replace(/\s+/g, "") + "\">", false)
            return
        }
        var tag = "<" + name
        if (name === "a") {
            var h = _link(attrs)
            if (h !== "") tag += " href=\"" + _escape(h) + "\""
        }
        if (attrs.align && /^(?:left|right|center|justify)$/i.test(attrs.align)) tag += " align=\"" + attrs.align + "\""
        var st = attrs.style ? _style(attrs.style) : ""
        if (st !== "") tag += " style=\"" + st + "\""
        put(tag + ">", false)
    })
    return out.join("")
}

var ENTITIES = { nbsp: " ", amp: "&", lt: "<", gt: ">", quot: "\"", apos: "'",
                 auml: "ä", ouml: "ö", uuml: "ü", Auml: "Ä", Ouml: "Ö", Uuml: "Ü", szlig: "ß",
                 euro: "€", ndash: "–", mdash: "—", hellip: "…", bull: "•", middot: "·", copy: "©", reg: "®",
                 laquo: "«", raquo: "»", bdquo: "„", ldquo: "“", rdquo: "”", lsquo: "‘", rsquo: "’",
                 zwnj: "", zwj: "", shy: "", trade: "™", OElig: "Œ", oelig: "œ", Scaron: "Š", scaron: "š", sbquo: "‚" }
;(function() {
    var latin = ("nbsp iexcl cent pound curren yen brvbar sect uml copy ordf laquo not shy reg macr deg plusmn sup2 sup3"
               + " acute micro para middot cedil sup1 ordm raquo frac14 frac12 frac34 iquest Agrave Aacute Acirc Atilde Auml"
               + " Aring AElig Ccedil Egrave Eacute Ecirc Euml Igrave Iacute Icirc Iuml ETH Ntilde Ograve Oacute Ocirc Otilde"
               + " Ouml times Oslash Ugrave Uacute Ucirc Uuml Yacute THORN szlig agrave aacute acirc atilde auml aring aelig"
               + " ccedil egrave eacute ecirc euml igrave iacute icirc iuml eth ntilde ograve oacute ocirc otilde ouml divide"
               + " oslash ugrave uacute ucirc uuml yacute thorn yuml").split(" ")
    for (var i = 0; i < latin.length; ++i)
        if (!ENTITIES.hasOwnProperty(latin[i])) ENTITIES[latin[i]] = String.fromCharCode(160 + i)
})()

function _decode(t) {
    return t.replace(/&(?:#(\d{1,7})|#x([0-9a-f]{1,6})|([a-z][a-z0-9]{1,30}));/gi, function(all, dec, hex, name) {
        if (name) return ENTITIES.hasOwnProperty(name) ? ENTITIES[name] : all
        var c = dec ? parseInt(dec, 10) : parseInt(hex, 16)
        if (c === 160) return " "
        if (c < 32 || c > 0x10ffff || (c >= 0xd800 && c < 0xe000)) return ""
        if (c < 0x10000) return String.fromCharCode(c)
        c -= 0x10000
        return String.fromCharCode(0xd800 + (c >> 10), 0xdc00 + (c & 0x3ff))
    })
}

// Plain text of an HTML body. withLinks: a link keeps its address behind its
// text, or it could not be copied.
function toText(html, withLinks) {
    var out = []
    var link = "", from = 0
    _walk(html, function(t) { out.push(_decode(t.replace(/\s+/g, " "))) }, function(name, closing, attrs) {
        if (name === "a" && withLinks) {
            if (!closing) { link = _decode(_link(attrs)); from = out.length }
            else if (link !== "") {
                var shown = link.replace(/^(?:mailto|tel):/i, "")
                var t = out.slice(from).join("").trim()
                if (t !== link && t !== shown && t.replace(/[\s()\/-]/g, "") !== shown) out.push(" (" + shown + ")")
                link = ""
            }
        } else if (name === "td" || name === "th") out.push(" ")
        else if (name === "br" ? !closing : _has(BREAK, name)) out.push("\n")
    })
    return out.join("").replace(/[ \t]+/g, " ").replace(/ ?\n ?/g, "\n").replace(/\n{3,}/g, "\n\n").trim()
}
