import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import Nemo.Email 0.1
import SFMail.Gpg 1.0
import "RecipientRoles.js" as Roles
import "../agent"

// Einzelne Nachricht lesen. PGP/MIME wird vom nativen QMF-Krypto-Backend
// erkannt: Signaturstatus + Verschlüsselung werden angezeigt, mit Buttons zum
// Prüfen/Entschlüsseln. (Inline-PGP folgt in Phase C über unseren PgpEngine.)
Page {
    id: page
    allowedOrientations: defaultAllowedOrientations

    property int messageId: 0

    // Leaving the foreground aborts a running countdown at once, instead of only
    // suppressing it when it expires. Suppressing at expiry was not enough:
    // minimising the app and coming back inside the four seconds left the
    // countdown running, and it fired in the user's face on return (measured on
    // an armv7 device). Cancelling here makes the bar disappear the moment the app
    // goes away, so nothing is counting when the user comes back.
    readonly property bool appForeground: Qt.application.active
    onAppForegroundChanged: {
        if (!appForeground && remorsePopup.pending) {
            remorsePopup.cancel()
        }
    }
    // Same for leaving the page: a countdown must not outlive the page it was
    // started on, or it fires while the user is somewhere else.
    onStatusChanged: {
        if (status !== PageStatus.Active && remorsePopup.pending) {
            remorsePopup.cancel()
        }
        if (status === PageStatus.Active) page._pushPassphraseAsk()
        else {
            page._selecting = false
            // A forward waiting for its attachments belongs to this page; it
            // must not open a composer on top of whatever the user went to.
            if (page._forwardWaiting) {
                forwardTimer.stop()
                page._forwardWaiting = false
                page._topNotice = ""
            }
        }
    }

    // Inline-PGP (nicht PGP/MIME) wird vom nativen Pfad nicht erkannt — wir
    // entschlüsseln/prüfen den Body dann selbst über das gpg2-Plugin.
    property string _inlinePlain: ""
    property string _inlineInfo: ""

    // S/MIME (PKI): "encrypted" | "signed" | "" (recomputed once the body is here).
    property string _smimeKind: ""
    property string _smimeInfo: ""
    property string _smimePlain: ""
    property bool _smimeImportNeeded: false   // sender cert found AND not yet in store
    // Verification result of an S/MIME signature (map from Smime.verifyMessage /
    // Smime.decryptFinished). Empty until a signature was actually checked — the
    // banner never claims "signed" on the strength of a Content-Type alone.
    property var _smimeSig: ({})
    readonly property string _smimeSigStatus: (page._smimeSig && page._smimeSig.status)
                                              ? page._smimeSig.status : ""
    // The S/MIME check is a chain of gpgsm and openssl runs on the GUI thread.
    // The store reports this message changed many times (flags, a sync after a
    // send) — also while the page lies under the composer — so the chain runs
    // until there is a verdict, and after an error at most a few times.
    property int _smimeChecks: 0
    function _refreshSmime() {
        if (!Gpg.smimeEnabled) { page._smimeKind = ""; page._smimeImportNeeded = false; page._smimeSig = ({}); return }
        // "unverifiable" is checked again (without gpgsm, so for free) until the
        // message is complete: a part still being fetched looks the same.
        if (page._smimeSigStatus === "unverifiable" && !page._isComplete()) page._smimeSig = ({})
        if (page._smimeChecks >= 3
            || (page._smimeSigStatus !== "" && page._smimeSigStatus !== "error")) return
        // Recognising the kind only reads the stored file; it stays free until
        // the message is actually there (a fresh IMAP account fetches later).
        page._smimeKind = Smime.messageKind(page.messageId)
        // For signed mails we can verify and check the store right away; for
        // encrypted ones the signature is inside, so both happen after Decrypt.
        if (page._smimeKind === "signed") {
            page._smimeSig = Smime.verifyMessage(page.messageId)
            // Nothing to count and nothing to import yet while the signature
            // part is missing (it may still be on its way).
            if (page._smimeSigStatus === "unverifiable") { page._smimeImportNeeded = false; return }
            page._smimeChecks++
            page._smimeImportNeeded = Smime.senderCertMissing(page.messageId)
        } else {
            page._smimeImportNeeded = false
        }
    }
    // Who signed, as verified — the address out of the certificate, not a name
    // the message chose for itself.
    function _smimeSigWho() {
        var g = page._smimeSig
        if (!g) return "?"
        if (g.emails && g.emails.length > 0) return "" + g.emails[0]
        return g.subject ? ("" + g.subject) : "?"
    }
    // The certificate's addresses against the address the mail claims to come
    // from — the same cross-check as for OpenPGP. A certificate without any
    // address cannot confirm the sender.
    readonly property bool _smimeFromMatches: {
        var g = page._smimeSig
        if (!g || !g.emails || g.emails.length === 0) return false
        var from = ("" + message.fromAddress).toLowerCase()
        var lt = from.indexOf("<")
        if (lt >= 0) { var gt = from.indexOf(">", lt + 1); if (gt > lt) from = from.substring(lt + 1, gt) }
        from = from.trim()
        for (var i = 0; i < g.emails.length; ++i) if (("" + g.emails[i]).toLowerCase() === from) return true
        return false
    }
    // Colour and wording of the S/MIME signature line follow the VERIFIED state.
    function _smimeSigColor() {
        switch (page._smimeSigStatus) {
        case "good":           return page._smimeFromMatches ? "#4caf50" : "#ffa030"
        case "good-untrusted": return "#ffa030"
        case "multiple":       return "#ffa030"
        case "bad":            return "#ff5050"
        default:               return Theme.secondaryColor
        }
    }
    // Show the confirmation dialog for certificates found in this message.
    function _pushCertImport(source, arg) {
        var info = Smime.inspectCertImport(source, arg, "" + message.fromAddress)
        if (!info || !info.count) {
            page._smimeInfo = qsTr("No certificate to import: %1").arg(info && info.error ? info.error : "?")
            return
        }
        page._awaitingCertImport = true
        pageStack.push(Qt.resolvedUrl("SmimeImportDialog.qml"),
                       { info: info,
                         intro: qsTr("These certificates came with this message. Nothing is stored until you confirm.") })
    }
    // Attachments recovered from a decrypted PGP/MIME message (list of maps with
    // keys name, mimeType, path, url, isImage, size).
    property var _mimeAttachments: []
    // The encrypted PGP/MIME part may need downloading first; we then resume the
    // requested action. _pendingAction is "" | "decrypt" | "inspect".
    property string _pendingAction: ""
    property string _pendingPassphrase: ""
    property string _pendingEncLoc: ""   // SFOS 4.6: encrypted part location being fetched
    property bool _waitingForPart: false
    // A plain attachment the user asked for while it was still on the server.
    // This MUST live on the page, not in the list delegate: finishing the
    // download updates the message record, the attachment model resets, and
    // every delegate is destroyed and rebuilt — taking delegate-local state
    // with it. The rebuilt delegate then has the file but no memory of the
    // request, which is why the first tap did nothing and only a second one
    // (on an already-downloaded attachment) opened anything.
    property string _plainLoc: ""        // attachment location being fetched
    property string _plainAction: ""     // "" | "open" | "save"
    property string _plainName: ""       // display name for the target app
    property int _pendingKeyIndex: -1   // attachment index to import once downloaded
    property string _topNotice: ""      // transient info line at the top
    property bool _oversized: false     // decrypt hit the size cap (offer lift)
    // Cached copies of the body getters — reading them is NOT free.
    // EmailMessage::body() / htmlBody() are non-const getters: when the plain-text
    // container is not fully local they start a server fetch themselves
    // (emailmessage.cpp → requestMessageDownload()). For a PGP/MIME mail that is
    // ALWAYS the case, because the readable text sits inside the encrypted part —
    // so every binding that touched message.body produced one pointless
    // "retrieve messages" round trip. Those failed with "Unable to retrieve
    // messages for unconfigured account" and, worse, queued up behind the agent's
    // serial action queue (that is the error that showed up ~10 s after sending).
    // Read once, hand the value to every binding, and never touch it for encrypted
    // mail — there the plain text comes from our own decryption anyway.
    property string _body: ""
    property string _html: ""
    // Reading message.body is not free: for a message whose content is not on the
    // device yet, the getter asks the server — so calling it on every store change
    // queued a fresh retrieval each time, on top of the one downloadMessage()
    // already started. On a freshly synced account that turned every tap into a
    // burst of retrievals.
    //
    // It must still be read, though: the store flags do not always say that a
    // message is complete when it is (an inline-PGP mail here reports otherwise),
    // and refusing to read then leaves the reader empty. So: read until something
    // arrives, and cap the attempts for a message that stays incomplete.
    //
    // Plain text and HTML are cached SEPARATELY. htmlBody() does not simply read
    // what is there: it checks whether the HTML part is on the device and, if it
    // is not, returns nothing and asks the server for that part instead. Senders
    // who put everything into HTML and leave a one-line stub in the text part hit
    // exactly that — the stub arrives, the HTML part does not. A single shared
    // "read once" flag then stopped us from ever picking the HTML up when it
    // finally arrived, so the reader offered no HTML view at all for those mails.
    property bool _bodyRead: false
    property bool _htmlRead: false
    property int _bodyReadTries: 0
    property int _htmlReadTries: 0
    // Asking whether everything is here means reading the message's parts, so
    // the answer is kept once it is yes — a message that is here stays here,
    // and _syncBody() runs on every store change.
    property bool _complete: false
    function _isComplete() {
        if (page._complete) return true
        page._complete = Gpg.contentComplete(page.messageId)
        return page._complete
    }
    function _syncBody() {
        if (message.encryptionStatus === EmailMessage.Encrypted) {
            page._body = ""; page._html = ""; return
        }
        // Bounded even for complete messages: for some the getter stays empty
        // for good (an S/MIME envelope has no text body), and every store
        // change would otherwise read — and possibly request — it once more.
        page._isComplete()
        if (!page._bodyRead && page._bodyReadTries < 3) {
            page._bodyReadTries++
            page._body = message.body
            if (page._body !== "") page._bodyRead = true
        }
        // A few more tries for the HTML part: the first read only triggers its
        // download, the value arrives with one of the later store changes.
        if (!page._htmlRead && page._htmlReadTries < 6) {
            page._htmlReadTries++
            page._html = message.htmlBody
            if (page._html !== "") page._htmlRead = true
        }
    }

    // "Simple HTML" view (by request): render the HTML body WITHOUT loading any
    // external content (remote images/scripts are tracking vectors). Off by default.
    property bool _showHtml: false
    // HTML body of a decrypted message (PGP/MIME or S/MIME), taken from the
    // engine right after decryption. The store's own HTML getter cannot see
    // inside the encryption, so for encrypted mail this is the only source.
    property string _decHtml: ""
    readonly property string _htmlSrc: page._decHtml !== "" ? page._decHtml
                                     : (page._isEncrypted || page._smimeKind === "encrypted") ? ""
                                     : page._html
    readonly property bool _hasHtml: page._htmlSrc !== "" && page._htmlSrc.indexOf("<") >= 0
    // Signature result from OUR decryption ("Good signature from…", "Signed, but…").
    property string _sigResult: ""
    // Typed PGP verification result (see Gpg.decryptFinished): status, fpr, uid,
    // emails, validity. The banner is built from this, never from the text.
    property var _sigInfo: ({})
    readonly property string _sigStatus: (page._sigInfo && page._sigInfo.status) ? page._sigInfo.status : ""
    // Does the signing key carry the address the mail claims to come from? A key
    // can carry any name, so the address is the only cross-check that means
    // something — and it is the one an attacker cannot satisfy without the key.
    readonly property bool _sigFromMatches: {
        if (page._sigStatus === "" || page._sigStatus === "nokey") return true
        var em = page._sigInfo.emails
        // A key without any address cannot confirm the sender (as for S/MIME).
        if (!em || em.length === 0) return false
        var from = ("" + message.fromAddress).toLowerCase()
        var lt = from.indexOf("<")
        if (lt >= 0) { var gt = from.indexOf(">", lt + 1); if (gt > lt) from = from.substring(lt + 1, gt) }
        from = from.trim()
        if (from === "") return true
        for (var i = 0; i < em.length; ++i) if (("" + em[i]).toLowerCase() === from) return true
        return false
    }
    function _sigWho() {
        var g = page._sigInfo
        if (!g) return "?"
        if (g.emails && g.emails.length > 0) return "" + g.emails[0]
        if (g.uid) return "" + g.uid
        return g.keyId ? ("0x" + g.keyId) : "?"
    }
    readonly property bool _bodyHasPgp: page._body.indexOf("-----BEGIN PGP MESSAGE-----") >= 0
    readonly property bool _bodyHasSignedBlock: page._body.indexOf("-----BEGIN PGP SIGNED MESSAGE-----") >= 0
    // "encrypted in any way" = native PGP/MIME OR an inline ciphertext block.
    readonly property bool _isEncrypted: message.encryptionStatus === EmailMessage.Encrypted || _bodyHasPgp
    // We have decrypted content available.
    readonly property bool _isDecrypted: _inlinePlain !== ""
    // Does this message actually carry an importable PUBLIC key? Strict so the
    // "Import sender's key" entry only shows when a key is plausibly present: the
    // inline armor marker, or an attachment that is a key (NEVER the encrypted.asc
    // ciphertext). The plugin re-validates by really parsing it before any import.
    readonly property bool _hasImportableKey: {
        var KEYHDR = "-----BEGIN PGP PUBLIC KEY BLOCK-----"
        if (page._inlinePlain && page._inlinePlain.indexOf(KEYHDR) >= 0) return true
        if (page._body && page._body.indexOf(KEYHDR) >= 0) return true
        for (var a = 0; a < page._mimeAttachments.length; ++a) {
            var nm = ("" + page._mimeAttachments[a].name).toLowerCase()
            var mt = ("" + page._mimeAttachments[a].mimeType).toLowerCase()
            if (nm.indexOf("encrypted.asc") >= 0) continue
            if (mt.indexOf("pgp-keys") >= 0 || nm.indexOf("pubkey") >= 0
                || nm.indexOf(".asc") >= 0 || nm.indexOf(".gpg") >= 0) return true
        }
        return _keyAttachmentIndex() >= 0
    }
    // A REAL native signature (ignore the bogus Failure/Unchecked states QMF
    // reports on plain unsigned mails).
    readonly property bool _hasNativeSig: message.signatureStatus === EmailMessage.SignedValid
                                          || message.signatureStatus === EmailMessage.SignedInvalid
                                          || message.signatureStatus === EmailMessage.SignedExpired
                                          || message.signatureStatus === EmailMessage.SignedMissing

    // One shared, process-wide agent (see qml/agent/MailAgent.qml). Declaring an
    // EmailAgent per page hijacks the plugin's internal singleton pointer and
    // leaves it dangling when the page is destroyed — that is the delete crash.
    // The property keeps the old name so every emailAgent.* call below is unchanged.
    property var emailAgent: MailAgent
    Connections {
        target: MailAgent
        // SFOS 4.6 has no EmailMessage.attachmentModel — we download the encrypted
        // part via EmailAgent.downloadAttachment() and get its file path here.
        onAttachmentPathChanged: {
            if (page._pendingEncLoc !== "" && attachmentLocation === page._pendingEncLoc
                && ("" + filepath) !== "") {
                var a = page._pendingAction, pp = page._pendingPassphrase
                page._pendingEncLoc = ""; page._pendingAction = ""; page._pendingPassphrase = ""
                page._inlineInfo = ""
                page._runEncAction("" + filepath, a, pp)
            }
            // A plain attachment the user asked to open or save: the agent tells
            // us where it landed. This is the same notification the attachment
            // model listens to, so it arrives even though the model reset just
            // threw the delegate away.
            page._finishPlainAttachment("" + attachmentLocation, "" + filepath)
            page._retryForward()
        }
        // Without this a failed download leaves "Downloading attachment…" on
        // screen for ever and the next tap looks like it does nothing.
        onAttachmentDownloadStatusChanged: {
            if (page._plainAction === "" || ("" + attachmentLocation) !== page._plainLoc) return
            if (status === EmailAgent.Failed || status === EmailAgent.FailedToSave
                || status === EmailAgent.Canceled) {
                plainAttTimeout.stop()
                page._plainAction = ""; page._plainLoc = ""; page._plainName = ""
                page._topNotice = qsTr("Could not load the attachment")
            }
        }
    }

    Connections {
        target: Gpg
        // Inline-PGP (decryptText): plain body only.
        // The engine singleton talks to every live reader page; only the page the
        // user is actually on may take a result (these signals carry no message
        // id, so a second reader would otherwise show a foreign plaintext).
        onDecryptFinished: {
            if (!page._awaitingCrypto) return
            page._awaitingCrypto = false
            if (!ok && error === page._needPassphrase) {
                page._askPassphraseThen(qsTr("To decrypt this message"), function(p) {
                    page._awaitingCrypto = true
                    Gpg.decryptText(page._body, p)
                })
                return
            }
            if (ok) {
                page._inlinePlain = text
                page._sigResult = signedBy
                page._sigInfo = sig ? sig : ({})
                page._inlineInfo = signedBy.length > 0 ? signedBy : qsTr("Decrypted")
                // The list badge means "carries a signature we could verify" —
                // a forged or unverifiable one must not earn it.
                if (page._sigStatus === "good") Gpg.rememberSigned(page.messageId, signedBy)
            } else {
                page._inlineInfo = error  // already human-friendly from the plugin
            }
        }
        // PGP/MIME (decryptMimeFile): body text + attachments/images.
        onDecryptMimeFinished: {
            if (!page._awaitingCrypto) return
            page._awaitingCrypto = false
            if (!ok && error === page._needPassphrase) {
                page._inlineInfo = ""
                page._askPassphraseThen(qsTr("To decrypt this message"), function(p) {
                    page._ensureEncPart("decrypt", p)
                })
                return
            }
            if (ok) {
                page._inlinePlain = text !== "" ? text : qsTr("(no text — see attachments below)")
                page._mimeAttachments = attachments
                page._decHtml = Gpg.takeLastHtml()
                page._decOriginal = Gpg.takeLastOriginal()
                page._refreshInvite()
                page._sigResult = signedBy
                page._sigInfo = sig ? sig : ({})
                page._inlineInfo = signedBy.length > 0 ? signedBy
                                   : (attachments.length > 0
                                      ? qsTr("Decrypted — %1 attachment(s)").arg(attachments.length)
                                      : qsTr("Decrypted"))
                if (page._sigStatus === "good") Gpg.rememberSigned(page.messageId, signedBy)
                page._readProtectedHeaders()
            } else {
                page._inlineInfo = error
            }
        }
        // Result of an answer to an invitation; every other send belongs to a composer.
        onSendFinished: {
            if (!page._inviteSending) return
            page._inviteSending = false
            if (!ok) {
                page._topNotice = qsTr("The answer could not be sent: %1").arg(error)
                return
            }
            page._inviteAnswered = page._invitePartstat
            page._topNotice = qsTr("The answer is in the outbox and is being sent.")
            if (page._inviteThenOpen) page._openInvite()
        }
        onImportFinished: {
            if (!page._awaitingKeyFlow) return
            page._awaitingKeyFlow = false
            page._topNotice = ok ? qsTr("Imported %1 key(s) into your keyring.").arg(imported)
                                 : qsTr("Key import failed: %1").arg(error)
        }
        // A key was found in the message → let the user confirm (with revoked/
        // expired/conflict warnings) before it actually lands in the keyring.
        onKeyImportCandidate: {
            if (!page._awaitingKeyFlow) return
            pageStack.push(Qt.resolvedUrl("KeyImportDialog.qml"), { info: info })
        }
        // A decrypt hit the anti-DoS size cap → offer a one-time "load without limit".
        onOversizedContent: if (page._awaitingCrypto) page._oversized = true
    }

    // "Open with…": decrypted attachments live in the app's private data dir, which
    // Sailjail hides from the target app (it would see 0 bytes / "corrupt"). Stage a
    // world-readable copy under ~/Downloads/sfmail/ first, then open THAT path.
    function _openWith(src, name) {
        var p = Gpg.stageForOpen(src, name)
        if (p && p.length > 0)
            Qt.openUrlExternally("file://" + p)
        else
            page._topNotice = qsTr("Could not open the attachment")
    }

    // --- Plain attachments that still have to come off the server -----------
    // Ask for the part and remember what to do with it. The bookkeeping stays
    // on the page because the attachment model resets once the download lands
    // (see _plainLoc above).
    function _startPlainAttachment(loc, name, action) {
        if (loc === "" || loc === "undefined") {
            page._topNotice = qsTr("Could not load the attachment")
            return
        }
        page._plainLoc = loc
        page._plainName = name
        page._plainAction = action
        page._topNotice = qsTr("Downloading attachment…")
        plainAttTimeout.restart()
        message.downloadAttachment(loc)
    }
    // The part arrived (either via the agent's path signal or found in the
    // model afterwards) — carry out what the user asked for.
    function _finishPlainAttachment(loc, filepath) {
        if (page._plainAction === "" || loc !== page._plainLoc || filepath === "") return
        var a = page._plainAction, nm = page._plainName
        page._plainAction = ""; page._plainLoc = ""; page._plainName = ""
        plainAttTimeout.stop()
        page._topNotice = ""
        if (a === "open") page._openWith(filepath, nm)
        else if (a === "save") page._saveAs(filepath, nm)
    }
    // If neither the path signal nor a failure ever arrives — the framework can
    // decide it already handed the part over — the notice would sit there for
    // good and the next tap would look dead. Give up after a while and say so.
    Timer {
        id: plainAttTimeout
        interval: 25000
        onTriggered: {
            if (page._plainAction === "") return
            page._plainAction = ""; page._plainLoc = ""; page._plainName = ""
            page._topNotice = qsTr("Could not load the attachment")
        }
    }
    // Fallback for the case where the path signal never reaches us: whenever
    // the message record changes, look the pending part up in the model.
    function _retryPlainAttachment() {
        if (page._plainAction === "") return
        var am = message.attachmentModel
        if (!am) return
        for (var i = 0; i < am.count; ++i) {
            if (("" + am.location(i)) !== page._plainLoc) continue
            var u = "" + am.url(i)
            if (u !== "") page._finishPlainAttachment(page._plainLoc, u)
            return
        }
    }

    // Sanitize HTML for the "Simple HTML" view: keep text and structure, but strip
    // anything that would load external content or run code. Qt's RichText renderer
    // has no JavaScript, so scripts are inert anyway; the real risk is <img src=http…>
    // (tracking pixels) which the renderer WOULD fetch — those are removed. Inline
    // data: images are already part of the message, so they are kept.
    function _simpleHtml(html) {
        var s = "" + html
        s = s.replace(/<script\b[^>]*>[\s\S]*?<\/script>/gi, "")
        s = s.replace(/<style\b[^>]*>[\s\S]*?<\/style>/gi, "")
        s = s.replace(/<head\b[^>]*>[\s\S]*?<\/head>/gi, "")
        s = s.replace(/<link\b[^>]*>/gi, "")
        s = s.replace(/<meta\b[^>]*>/gi, "")
        s = s.replace(/<iframe\b[^>]*>[\s\S]*?<\/iframe>/gi, "")
        // Drop every <img> unless its ONLY source is an inline data: URI.
        // Testing "does a data: source appear somewhere in the tag" is not
        // enough: Qt's rich-text parser takes the LAST src it sees and also
        // accepts "source" as an alias, so <img src="data:…" src="http://…">
        // would still fetch. Every source-ish attribute must be a data: URI.
        s = s.replace(/<img\b[^>]*>/gi, function(tag) {
            var re = /\b(?:src|source|lowsrc|dynsrc|srcset)\s*=\s*("[^"]*"|'[^']*'|[^\s>]*)/gi
            var m, seen = 0
            while ((m = re.exec(tag)) !== null) {
                ++seen
                var v = ("" + m[1]).replace(/^["']|["']$/g, "").replace(/^\s+/, "")
                if (!/^data:/i.test(v)) return ""
            }
            return seen > 0 ? tag : ""
        })
        s = s.replace(/background\s*=\s*("[^"]*"|'[^']*'|[^\s>]*)/gi, "")
        s = s.replace(/url\(([^)]*)\)/gi, "")               // CSS url() refs
        s = s.replace(/\son\w+\s*=\s*("[^"]*"|'[^']*'|[^\s>]*)/gi, "")  // on* handlers
        // Readability on a phone: drop the mail's own tiny font sizes and fixed
        // pixel widths/heights so the text uses our base font and reflows to the
        // screen width instead of rendering as a shrunken desktop layout.
        s = s.replace(/font-size\s*:\s*[^;"']*/gi, "")          // CSS font-size
        s = s.replace(/\bsize\s*=\s*("[^"]*"|'[^']*'|[^\s>]*)/gi, "")  // <font size=>
        s = s.replace(/\b(width|height)\s*=\s*("[^"]*"|'[^']*'|[^\s>]*)/gi, "")  // attrs
        s = s.replace(/\b(?:max-|min-)?(?:width|height)\s*:\s*[^;"']*/gi, "")    // CSS
        // Linearize table layouts. E-mail uses <table> purely for layout; Qt's
        // RichText renderer squeezes a cell below one word's width on a narrow
        // (portrait) screen, which then breaks text one character per line. Flatten
        // tables to normal flow: rows become line breaks, cells become spaces.
        s = s.replace(/<\/?(?:table|tbody|thead|tfoot|colgroup|col)\b[^>]*>/gi, "")
        s = s.replace(/<tr\b[^>]*>/gi, "<br>")
        s = s.replace(/<\/(?:tr|td|th)\s*>/gi, " ")
        s = s.replace(/<(?:td|th)\b[^>]*>/gi, " ")
        s = s.replace(/white-space\s*:\s*nowrap/gi, "")         // never force no-wrap
        // Colour is laid out for white paper, and we are not white paper. A mail
        // that sets "#333 on #fff" turns into dark grey on a dark screen; a mail
        // whose light text sits on a dark background IMAGE keeps, once that image
        // is removed, only its pale fallback colour. Both are unreadable, and no
        // rule can repair a pair of colours after one half of it is gone. So drop
        // colour altogether and let the theme decide — this view is for reading,
        // not for the sender's design. Links stay visible via the item's linkColor.
        s = s.replace(/(?:background-)?color\s*:\s*[^;"']*/gi, "")   // CSS fore/background
        s = s.replace(/\bbackground\s*:\s*[^;"']*/gi, "")           // CSS shorthand
        s = s.replace(/\bbgcolor\s*=\s*("[^"]*"|'[^']*'|[^\s>]*)/gi, "")
        s = s.replace(/\b(?:color|text|link|vlink|alink)\s*=\s*("[^"]*"|'[^']*'|[^\s>]*)/gi, "")
        // The removed images leave their empty blocks behind — without this the
        // text is torn apart by holes where the pictures used to be.
        for (var i = 0; i < 3; ++i)
            s = s.replace(/<(p|div|span)\b[^>]*>(?:\s|&nbsp;|<br\s*\/?>)*<\/\1>/gi, "")
        s = s.replace(/(?:<br\s*\/?>\s*){3,}/gi, "<br><br>")
        return s
    }
    // Readable plain text from an HTML body (used when a mail has NO plain-text part).
    function _htmlToText(html) {
        var s = "" + html
        s = s.replace(/<script[\s\S]*?<\/script>/gi, "").replace(/<style[\s\S]*?<\/style>/gi, "")
        s = s.replace(/<head[\s\S]*?<\/head>/gi, "")
        s = s.replace(/<(br|\/p|\/div|\/tr|\/h[1-6])\b[^>]*>/gi, "\n")
        s = s.replace(/<[^>]+>/g, " ")
        s = s.replace(/&nbsp;/gi, " ").replace(/&amp;/gi, "&").replace(/&lt;/gi, "<")
             .replace(/&gt;/gi, ">").replace(/&quot;/gi, "\"").replace(/&#3[49];/g, "'")
        s = s.replace(/\n[ \t]*\n[ \t]*\n+/g, "\n\n").replace(/[ \t]+/g, " ")
        return s.trim()
    }

    // What the body shows. The plain chain is shared by the label and the
    // selectable copy, so both hold the same text.
    readonly property bool _htmlShown: page._showHtml && page._hasHtml
    function _plainShown() {
        return page._smimePlain !== "" ? page._smimePlain
             : page._inlinePlain !== "" ? page._inlinePlain
             : page._body !== "" ? page._body
             : page._hasHtml ? page._htmlToText(page._htmlSrc)
             // An invitation can be the whole message; its description is then
             // the only text there is.
             : page._invite.description ? "" + page._invite.description
             : ""
    }

    // Text form of the HTML body for selecting: a link keeps its address
    // behind its text, otherwise it could not be copied.
    function _htmlToSelectableText(html) {
        var s = ("" + html).replace(/<a\b[^>]*?\bhref\s*=\s*(?:"([^"]*)"|'([^']*)')[^>]*>([\s\S]*?)<\/a>/gi,
            function(m, dq, sq, inner) {
                var url = (dq || sq || "").trim()
                var shown = url.replace(/^mailto:/i, "")
                var t = inner.replace(/<[^>]+>/g, "").trim()
                if (!/^(https?:|mailto:)/i.test(url) || t === url || t === shown) return inner
                return inner + " (" + shown + ")"
            })
        return page._htmlToText(s)
    }

    // Selecting: the label gives way to a read-only TextArea with the same
    // text. In the plain view both lay out alike, so the word under the finger
    // is selected right away; the HTML view becomes text, and a second press
    // picks the word.
    property bool _selecting: false
    property string _selectText: ""
    function _startSelect(x, y) {
        var plain = !page._htmlShown
        var t = plain ? page._plainShown() : page._htmlToSelectableText(page._htmlSrc)
        if (t === "") return
        page._selectText = t
        page._selecting = true
        var ta = selectLoader.item
        if (!ta) return
        ta.forceActiveFocus()
        if (!plain) return
        var p = bodyBox.mapToItem(ta._editor, x, y)
        ta._editor.cursorPosition = ta._editor.positionAt(p.x, p.y)
        ta._editor.selectWord()
        if (ta._editor.selectedText !== "") ta._editor.copy()
    }
    // --- Calendar invitation ---------------------------------------------
    // The mail framework lists a calendar part neither as text nor as an
    // attachment, so without this an invitation is a mail with something
    // missing. {} when there is none (see Gpg.calendarInvite).
    property var _invite: ({})
    readonly property bool _hasInvite: page._invite.present !== undefined
    readonly property bool _inviteOpen: page._invite.present === true
    readonly property bool _inviteCancelled: page._invite.method === "CANCEL"
    // Only a request asks for an answer, and only an organizer can receive it.
    readonly property bool _inviteAnswerable: page._inviteOpen && page._invite.method === "REQUEST"
                                              && ("" + page._invite.organizer) !== ""
    property bool _inviteSending: false
    property string _inviteAnswered: ""    // ACCEPTED | TENTATIVE | DECLINED
    property string _invitePartstat: ""
    property bool _inviteThenOpen: false
    function _refreshInvite() {
        if (page._inviteOpen) return
        // Encrypted: only the decrypted entity can say anything.
        if (page._wasEncrypted && page._decOriginal === "") return
        page._invite = Gpg.calendarInvite(page.messageId, page._wasEncrypted ? page._decOriginal : "")
        if (page._invite.answered) page._inviteAnswered = "" + page._invite.answered
    }
    function _inviteTitle() {
        switch ("" + page._invite.method) {
        case "REQUEST": return qsTr("Invitation")
        case "CANCEL":  return qsTr("The organizer cancelled this event")
        case "REPLY":   return qsTr("Answer to an invitation")
        default:        return qsTr("Calendar event")
        }
    }
    function _inviteWhen() {
        var i = page._invite
        if (!i.start) return ""
        var day = Format.formatDate(i.start, Formatter.DateFull)
        var lastDay = Format.formatDate(i.end, Formatter.DateFull)
        var t
        if (i.allDay) {
            t = day === lastDay ? day : day + " – " + lastDay
        } else {
            var from = Format.formatDate(i.start, Formatter.TimeValue)
            var to = Format.formatDate(i.end, Formatter.TimeValue)
            t = day + ", " + from
            if (day !== lastDay) t += " – " + lastDay + ", " + to
            else if (from !== to) t += " – " + to
        }
        // Unknown time zone: say whose clock this is instead of guessing.
        if (("" + i.foreignZone) !== "") t += " (" + i.foreignZone + ")"
        return t
    }
    function _answerText(partstat) {
        return partstat === "ACCEPTED" ? qsTr("Accepted")
             : partstat === "TENTATIVE" ? qsTr("Tentatively accepted")
             : partstat === "DECLINED" ? qsTr("Declined") : ""
    }
    function _openInvite() {
        var p = Gpg.exportInvite(page.messageId, page._wasEncrypted ? page._decOriginal : "")
        if (p === "") page._topNotice = qsTr("Could not open the attachment")
        else page._openWith(p, "invitation.ics")
    }
    function _answerInvite(partstat) {
        if (page._inviteSending) return
        var hidden = page._wasEncrypted
        var dlg = pageStack.push(Qt.resolvedUrl("InviteReplyDialog.qml"),
                                 { invite: page._invite, partstat: partstat,
                                   fromAddress: "" + message.fromAddress,
                                   accountId: message.accountId, discreet: hidden })
        dlg.accepted.connect(function() {
            var what = page._answerText(partstat)
            var title = hidden ? "" : "" + page._invite.summary
            page._inviteSending = true
            page._invitePartstat = partstat
            page._inviteThenOpen = dlg.openCalendar
            Gpg.sendInviteReply(page.messageId, hidden ? page._decOriginal : "",
                                dlg.replyAccountId, dlg.attendee, dlg.fromAlias, partstat,
                                title !== "" ? what + ": " + title : what,
                                dlg.attendee + ": " + what, hidden)   // → onSendFinished
        })
    }
    // An ordinary mail everybody can read. The calendar standard has a message
    // of its own for this, but many calendars ignore it without telling anyone.
    function _proposeOtherTime() {
        var smime = page._smimeKind !== ""
        var enc = page._wasEncrypted
        var L = [qsTr("I would like to suggest another time for this event:"), ""]
        if (page._invite.summary) L.push("" + page._invite.summary)
        L.push(page._inviteWhen())
        L.push("")
        L.push(qsTr("My suggestion:") + " ")
        pageStack.push(Qt.resolvedUrl("ComposerPage.qml"),
                       { replyTo: "" + page._invite.organizer,
                         subjectPrefill: enc ? "Re: " + page._shownSubject
                                             : qsTr("Another time: %1").arg("" + page._invite.summary),
                         bodyPrefill: L.join("\n"),
                         replyAccountId: message.accountId,
                         encryptReply: enc, replyFormat: "mime",
                         cryptoKind: smime ? "smime" : "pgp",
                         cryptoKindFixed: false,
                         fromEncrypted: enc })
    }

    // --- Forwarding ------------------------------------------------------
    // The original goes out unchanged, as a part of its own after the note the
    // user writes: for an encrypted mail the decrypted entity (never the
    // ciphertext), for any other mail the stored message put back together.
    // That needs every part on the device, so missing ones are fetched first
    // and the composer opens once they are here.
    readonly property bool _wasEncrypted: page._isEncrypted || page._smimeKind === "encrypted"
    // Cache path of the decrypted entity, taken from the engine after decrypting.
    property string _decOriginal: ""
    property bool _forwardWaiting: false
    function _forward() {
        if ((page._isEncrypted && page._inlinePlain === "")
                || (page._smimeKind === "encrypted" && page._smimePlain === "")) {
            page._topNotice = qsTr("Decrypt the message first, then forward it.")
            return
        }
        if (page._wasEncrypted) {
            // Inline PGP has no MIME entity to carry; its text goes into the body.
            page._openForward(page._decOriginal)
            return
        }
        var path = Gpg.stageOriginalForForward(page.messageId)
        if (path !== "") { page._openForward(path); return }
        if (page._forwardWaiting) return
        page._forwardWaiting = true
        page._topNotice = qsTr("Loading the attachments for forwarding…")
        forwardTimer.restart()
        var am = message.attachmentModel
        var asked = false
        if (am) {
            for (var i = 0; i < am.count; ++i) {
                if (("" + am.url(i)) !== "" && Gpg.fileExists("" + am.url(i))) continue
                message.downloadAttachment(am.location(i))
                asked = true
            }
        }
        if (!asked) message.downloadMessage()
    }
    function _retryForward() {
        if (!page._forwardWaiting) return
        var path = Gpg.stageOriginalForForward(page.messageId)
        if (path === "") return
        forwardTimer.stop()
        page._forwardWaiting = false
        page._topNotice = ""
        page._openForward(path)
    }
    Timer {
        id: forwardTimer
        interval: 60000
        onTriggered: {
            if (!page._forwardWaiting) return
            page._forwardWaiting = false
            page._topNotice = qsTr("The message is not completely on the device, so it cannot be forwarded unchanged.")
        }
    }
    function _forwardSubject() {
        var subj = page._shownSubject
        return /^\s*(fwd?|wg)\s*:/i.test(subj) ? subj : "Fwd: " + subj
    }
    function _forwardBody(withText) {
        var L = ["", "", "-------- " + qsTr("Forwarded message") + " --------"]
        L.push(qsTr("From:") + " " + (message.fromDisplayName !== "" ? message.fromDisplayName + " " : "")
               + "<" + message.fromAddress + ">")
        L.push(qsTr("Date:") + " " + Format.formatDate(message.date, Formatter.Timepoint))
        L.push(qsTr("Subject:") + " " + page._shownSubject)
        if (page._shownTo !== "") L.push(qsTr("To:") + " " + page._shownTo)
        if (page._protectedTo === "" && message.cc && message.cc.length > 0)
            L.push(qsTr("Cc:") + " " + message.cc.join(", "))
        if (withText) { L.push(""); L.push(page._plainShown()) }
        return L.join("\n")
    }
    // original = path of the entity to carry unchanged; "" → the text goes
    // into the body (inline PGP, which has no entity).
    function _openForward(original) {
        if (page.status !== PageStatus.Active) return
        var enc = page._wasEncrypted
        var files = original !== ""
                ? [{ path: original, name: qsTr("Forwarded message") + ".eml",
                     mimeType: "message/rfc822", entity: true }]
                : page._mimeAttachments.map(function(m) {
                      return { path: "" + m.path, name: "" + m.name, mimeType: "" + m.mimeType } })
        pageStack.push(Qt.resolvedUrl("ComposerPage.qml"),
                       { subjectPrefill: page._forwardSubject(),
                         bodyPrefill: page._forwardBody(original === ""),
                         attachmentsPrefill: files,
                         replyAccountId: message.accountId,
                         // Encryption starts switched on for an encrypted original,
                         // but the kind follows the NEW recipients, not the old mail.
                         encryptReply: enc, replyFormat: "mime",
                         cryptoKind: page._smimeKind !== "" ? "smime" : "pgp",
                         cryptoKindFixed: false,
                         fromEncrypted: enc })
    }

    // "Save as…": let the user pick a destination folder, then copy the attachment.
    function _saveAs(src, name) {
        console.log("[diag] saveAs mid=" + page.messageId + " name=" + name + " src=" + src)
        pageStack.push(folderPickerComponent, { attSrc: src, attName: name })
    }
    Component {
        id: folderPickerComponent
        FolderPickerPage {
            property string attSrc: ""
            property string attName: ""
            allowedOrientations: defaultAllowedOrientations
            dialogTitle: qsTr("Save to folder")
            onSelectedPathChanged: {
                var p = Gpg.saveAttachmentTo(attSrc, attName, "" + selectedPath)
                console.log("[diag] saved mid=" + page.messageId + " -> " + p)
                page._topNotice = (p && p.length > 0)
                    ? qsTr("Saved to %1").arg(p) : qsTr("Could not save the attachment")
            }
        }
    }

    // Decrypt (shared by the Decrypt button and the "load without limit"
    // banner). Tried without a passphrase first: a key that has none decrypts
    // right away, and only a protected one brings up the dialog (see
    // _askPassphraseThen and the decrypt result handlers).
    function _decryptPrompt() {
        page._ensureEncPart("decrypt", "")
    }

    // Error text the engines give a decrypt that was tried without a passphrase
    // and found the key protected (kNeedPassphrase in both engines).
    readonly property string _needPassphrase: "need-passphrase"

    // Ask for the passphrase, then run(passphrase). The request comes out of a
    // decrypt result, which can arrive during a page transition or while
    // another page lies on top — the dialog waits until this page is in front.
    property var _passRetry: null
    property string _passInfo: ""
    function _askPassphraseThen(info, run) {
        page._passInfo = info
        page._passRetry = run
        page._pushPassphraseAsk()
    }
    function _pushPassphraseAsk() {
        if (page._passRetry && page.status === PageStatus.Active) passAskTimer.restart()
    }
    Timer {
        id: passAskTimer
        interval: 100
        onTriggered: {
            if (!page._passRetry || page.status !== PageStatus.Active) return
            if (pageStack.busy) { restart(); return }
            var run = page._passRetry
            page._passRetry = null
            var dlg = pageStack.push(Qt.resolvedUrl("PassphraseDialog.qml"), { info: page._passInfo })
            dlg.accepted.connect(function() { run(dlg.passphrase) })
        }
    }

    EmailMessage {
        id: message
        messageId: page.messageId
        autoVerifySignature: true
        onMessageDownloaded: { message.read = true; page._syncBody(); page._noteLoaded(); page._prefetchEncPart(); page._retryPending(); page._retryPendingKey(); page._refreshSmime(); page._loadPlainAttachments(); page._retryPlainAttachment(); page._retryForward(); page._refreshInvite() }
        onStoredMessageChanged: { page._syncBody(); page._noteLoaded(); page._prefetchEncPart(); page._retryPending(); page._retryPendingKey(); page._refreshSmime(); page._loadPlainAttachments(); page._retryPlainAttachment(); page._retryForward(); page._refreshInvite() }
        onInlinePartsDownloaded: { page._syncBody(); page._noteLoaded(); page._retryPending(); page._retryPendingKey(); page._loadPlainAttachments(); page._retryPlainAttachment(); page._retryForward(); page._refreshInvite() }
        // Without this the page waits for ever when the connection drops: the
        // "Downloading…" notice stays, a parked passphrase stays in memory, and
        // the 8-second timer then claims the message was already complete.
        onMessageDownloadFailed: page._downloadFailed(qsTr("The message could not be downloaded — no connection?"))
    }

    // Give up on a pending download: clear the parked action AND the passphrase,
    // and say what happened instead of leaving a stale notice.
    function _downloadFailed(reason) {
        dlNoticeTimer.stop()
        page._pendingAction = ""
        page._pendingPassphrase = ""
        page._pendingEncLoc = ""
        page._waitingForPart = false
        page._topNotice = reason
        page._inlineInfo = ""
    }

    // Feedback for "Download full message": if the download actually produced new
    // content the notice flips to "downloaded"; if nothing arrives within a few
    // seconds the message was already complete (the call is a no-op then).
    Timer {
        id: dlNoticeTimer
        interval: 8000
        onTriggered: {
            if (page._topNotice !== qsTr("Downloading the full message…")) return
            // Nothing arrived. Only claim completeness when the store agrees;
            // otherwise the download simply did not get through.
            page._topNotice = page._isComplete()
                              ? qsTr("The message is already fully downloaded.")
                              : qsTr("Could not download the message — no connection?")
        }
    }
    function _noteLoaded() {
        if (page._topNotice === qsTr("Downloading the full message…")) {
            dlNoticeTimer.stop()
            page._topNotice = qsTr("Message downloaded.")
        }
    }

    // Human-readable file size: < 1 MB in kB, ≥ 1 MB in MB.
    function _fmtSize(bytes) {
        var b = Number(bytes) || 0
        if (b >= 1048576) return (b / 1048576).toFixed(1) + " MB"
        return Math.max(1, Math.round(b / 1024)) + " kB"
    }

    // Plain (unencrypted) mails: list attachments straight from the raw MIME (works
    // on SFOS 4.6 too, which has no EmailMessage.attachmentModel). Encrypted/PGP/
    // S/MIME mails fill _mimeAttachments via their decrypt handlers instead.
    function _loadPlainAttachments() {
        // Only ENCRYPTED content goes through the decrypt path (which fills
        // _mimeAttachments). Plain AND signed-but-readable mails are parsed here.
        if (message.encryptionStatus === EmailMessage.Encrypted) return
        if (page._bodyHasPgp) return
        if (page._smimeKind === "encrypted") return
        if (message.numberOfAttachments <= 0) return
        // On SFOS 5.x the native attachmentModel works (and stores parts separately,
        // so the raw-MIME parse would find nothing) — use it there. Only on 4.6, which
        // has NO attachmentModel, do we parse attachments out of the raw message.
        if (message.attachmentModel) return
        var a = Smime.plainAttachments(page.messageId)
        if (a && a.length > 0) page._mimeAttachments = a
    }

    Component.onCompleted: {
        message.read = true
        // Fetch the whole message unless every part of it is already here: for
        // PGP/MIME the ciphertext part has to be on disk before anything can be
        // decrypted, and attachments are read out of the raw message on the
        // older platform.
        //
        // The "already here" question is worth asking carefully, because asking
        // the server for a message it no longer keeps is what makes the local
        // copy disappear — reported from the field, and measured here. It is
        // answered by looking at the message's parts, not at the store's marks:
        // those are set together on every incoming message and one of them is
        // set precisely because content exists, so they never said yes.
        var _ready = page._isComplete()
        page._syncBody()   // fills the cache only when the content is local
        var _needDl = !_ready
        console.log("[diag] open mid=" + page.messageId + " atts=" + message.numberOfAttachments
                + " bodyEmpty=" + (page._body === "") + " enc=" + message.encryptionStatus
                + " hasModel=" + (!!message.attachmentModel) + " complete=" + _ready
                + " bodyLen=" + page._body.length + " htmlLen=" + page._html.length
                + " [" + Gpg.contentState(page.messageId) + "]"
                + " -> downloadMessage=" + _needDl)
        if (_needDl)
            message.downloadMessage()
        page._prefetchEncPart()
        page._refreshSmime()
        page._loadPlainAttachments()
        page._refreshInvite()
    }

    // S/MIME results (the Smime singleton comes from SFMail.Gpg too).
    Connections {
        target: Smime
        onDecryptFinished: {
            // Singleton signal: a second reader page must ignore a result that
            // belongs to another message (the engine echoes the id back).
            if (messageId !== page.messageId) return
            if (!ok && error === page._needPassphrase) {
                page._smimeInfo = ""
                page._askPassphraseThen(qsTr("To decrypt this S/MIME message"), function(p) {
                    Smime.decryptMessage(page.messageId, p)
                })
                return
            }
            if (ok) { page._smimePlain = text
                      page._mimeAttachments = Smime.takeLastAttachments()  // show/save like PGP
                      page._decHtml = Smime.takeLastHtml()
                      page._decOriginal = Smime.takeLastOriginal()
                      page._refreshInvite()
                      page._smimeImportNeeded = (signer === "cert-new")
                      page._smimeSig = sig ? sig : ({})
                      page._smimeInfo = qsTr("Decrypted") }
            else {
                var e = ("" + error).toLowerCase()
                page._smimeInfo = (e.indexOf("not found") >= 0 || e.indexOf("certificate") >= 0)
                    ? qsTr("Your certificate isn't installed yet — open “S/MIME certificates” in the menu to import your .p12")
                    : qsTr("Decrypt failed: %1").arg(error)
            }
        }
        onImportFinished: {
            // Same reasoning as the crypto results above: the import is confirmed
            // in a dialog that sits on top of this page.
            if (!page._awaitingCertImport) return
            page._awaitingCertImport = false
            if (ok) {
                page._smimeImportNeeded = false      // now in the store → hide button
                page._smimeChecks = 0                // trust may have changed the result
                page._smimeSig = ({})
                page._refreshSmime()
            }
            page._smimeInfo = ok ? qsTr("Sender certificate imported")
                                 : qsTr("Import: %1").arg(error)
        }
    }

    // Download the encrypted PGP/MIME part ahead of time so the first Decrypt /
    // Encryption-info tap succeeds (the attachment url is empty until fetched).
    function _prefetchEncPart() {
        if (message.encryptionStatus !== EmailMessage.Encrypted) return
        var i = _encPartIndex()
        if (i < 0) return
        if (("" + message.attachmentModel.url(i)) === "")
            message.downloadAttachment(message.attachmentModel.location(i))
    }

    // Locate the encrypted PGP/MIME part (e.g. "encrypted.asc") among the
    // attachments and return its local file path/URL ("" if not found).
    // Index of the encrypted PGP/MIME part among the attachments, or -1.
    function _encPartIndex() {
        var am = message.attachmentModel
        if (!am) return -1
        for (var i = 0; i < am.count; ++i) {
            var name = ("" + am.displayName(i)).toLowerCase()
            var mime = ("" + am.mimeType(i)).toLowerCase()
            if (name.indexOf("encrypted.asc") >= 0 || mime.indexOf("pgp") >= 0
                || mime.indexOf("octet-stream") >= 0)
                return i
        }
        if (am.count === 1) return 0   // single-part PGP/MIME → the ciphertext
        return -1
    }

    // file:// URL of the encrypted part if already on disk, otherwise "".
    function _encPartUrl() {
        var i = _encPartIndex()
        if (i < 0) return ""
        return ("" + message.attachmentModel.url(i))
    }

    // Ensure the encrypted part is downloaded, THEN run action: "decrypt"/"inspect".
    // The QMF attachment url stays empty until the part is fetched, so a plain
    // location is not a usable file path — we must download first.
    function _ensureEncPart(action, passphrase) {
        var am = message.attachmentModel

        // --- SFOS 5.x path: EmailMessage.attachmentModel is available ---
        if (am) {
            var i = _encPartIndex()
            if (i < 0) { page._inlineInfo = qsTr("Encrypted part not found"); return }
            var url = ("" + am.url(i))
            if (url !== "") { page._runEncAction(url, action, passphrase); return }
            page._pendingAction = action; page._pendingPassphrase = passphrase; page._waitingForPart = true
            page._inlineInfo = qsTr("Downloading encrypted part…")
            message.downloadAttachment(am.location(i))
            return
        }

        // --- SFOS 4.6 path: no attachmentModel. Use the attachments location list
        //     + EmailAgent.downloadAttachment(); the file path arrives via the
        //     agent's attachmentPathChanged signal (see EmailAgent above). ---
        var atts = message.attachments
        if (!atts || atts.length === 0) { page._inlineInfo = qsTr("Encrypted part not found"); return }
        // NB: on 4.6 message.attachments holds the display NAMES ("encrypted.asc"),
        // NOT QMF locations. EmailAgent.downloadAttachment() needs a location
        // "<msgId>-<part>" — passing a name segfaults QMF. The encrypted.asc is the
        // data part (part 2) of the multipart/encrypted, so build the location.
        var raw = "" + atts[atts.length - 1]
        var loc = /^[0-9]+-[0-9]+$/.test(raw) ? raw : ("" + page.messageId + "-2")
        page._pendingAction = action; page._pendingPassphrase = passphrase; page._pendingEncLoc = loc
        page._inlineInfo = qsTr("Downloading encrypted part…")
        emailAgent.downloadAttachment(page.messageId, loc)
    }

    // The crypto engines are singletons: their results reach EVERY live reader
    // page. Correlating on "am I the page on top" is wrong — decryption is
    // started from a passphrase dialog that sits ABOVE this page, so the result
    // arrives while this page is not the active one and would be discarded.
    // What identifies the right recipient is who asked, so that is what is
    // recorded here, immediately before each call into the engine.
    property bool _awaitingCrypto: false      // decrypt / verify of this message
    property bool _awaitingKeyFlow: false     // inspect + import of a key found here
    property bool _awaitingCertImport: false  // S/MIME certificate import started here

    function _runEncAction(url, action, passphrase) {
        if (action === "decrypt") {
            page._oversized = false   // reset; re-set by onOversizedContent if it trips again
            page._awaitingCrypto = true
            Gpg.decryptMimeFile(url, passphrase)
        } else if (action === "inspect") {
            pageStack.push(Qt.resolvedUrl("CryptoInfoPage.qml"),
                           { info: Gpg.encryptionInfo(url),
                             senderEmail: ("" + message.fromAddress),
                             visibleAddresses: page._infoRecipients(),
                             importKey: function() { return page._importKeyFromMessage() } })
        }
    }

    // Called when the message/attachment store updates — resume a pending action
    // once the encrypted part has finished downloading.
    function _retryPending() {
        if (!page._waitingForPart || page._pendingAction === "") return
        var url = _encPartUrl()
        if (url === "") return
        page._waitingForPart = false
        var a = page._pendingAction, pp = page._pendingPassphrase
        page._pendingAction = ""; page._pendingPassphrase = ""
        if (page._inlineInfo === qsTr("Downloading encrypted part…")) page._inlineInfo = ""
        page._runEncAction(url, a, pp)
    }

    // --- Import the sender's public key from this message -------------------
    function _keyAttachmentIndex() {
        var am = message.attachmentModel
        if (!am) return -1
        for (var i = 0; i < am.count; ++i) {
            var name = ("" + am.displayName(i)).toLowerCase()
            var mime = ("" + am.mimeType(i)).toLowerCase()
            if (name.indexOf("encrypted.asc") >= 0) continue   // that's the ciphertext
            if (mime.indexOf("pgp-keys") >= 0 || name.indexOf(".asc") >= 0
                || name.indexOf(".gpg") >= 0 || name.indexOf("pubkey") >= 0
                || name.indexOf("public") >= 0 || name.indexOf("0x") >= 0)
                return i
        }
        return -1
    }

    // Try to import the sender's public key from this message. For an ENCRYPTED
    // mail the key (if included) sits in the DECRYPTED content, not the outer
    // attachments, so we look there first. Returns a status string for the caller
    // to show; "" means an import was started (result comes via importFinished).
    function _importKeyFromMessage() {
        page._topNotice = ""
        var KEYHDR = "-----BEGIN PGP PUBLIC KEY BLOCK-----"
        // Found a key → INSPECT it first (revoked/expired/conflict checks); the
        // actual import happens only after the user confirms in KeyImportDialog.
        // 1) inline key block in the decrypted text or the outer body
        var fromAddr = "" + message.fromAddress
        var texts = [page._inlinePlain, page._body]
        for (var t = 0; t < texts.length; ++t) {
            if (texts[t] && texts[t].indexOf(KEYHDR) >= 0) {
                page._awaitingKeyFlow = true
                Gpg.inspectKeyForImport(texts[t], fromAddr); return ""
            }
        }
        // 2) a key file among the DECRYPTED attachments
        for (var a = 0; a < page._mimeAttachments.length; ++a) {
            var att = page._mimeAttachments[a]
            var nm = ("" + att.name).toLowerCase()
            var mt = ("" + att.mimeType).toLowerCase()
            if (mt.indexOf("pgp-keys") >= 0 || nm.indexOf(".asc") >= 0 || nm.indexOf(".gpg") >= 0
                || nm.indexOf("pubkey") >= 0 || nm.indexOf("public") >= 0 || nm.indexOf("0x") >= 0) {
                page._awaitingKeyFlow = true
                Gpg.inspectKeyFileForImport("" + att.path, fromAddr); return ""
            }
        }
        // 3) a key file among the OUTER attachments (rare for encrypted mail)
        var i = _keyAttachmentIndex()
        if (i >= 0) {
            var url = ("" + message.attachmentModel.url(i))
            if (url !== "") {
                page._awaitingKeyFlow = true
                Gpg.inspectKeyFileForImport(url.indexOf("file://") === 0 ? url.substring(7) : url, fromAddr); return ""
            }
            page._pendingKeyIndex = i
            message.downloadAttachment(message.attachmentModel.location(i))
            return qsTr("Downloading key…")
        }
        return qsTr("No PGP key found in this message — the sender did not include their public key. Get it from a keyserver or import the .asc file via the Keys page.")
    }

    function _retryPendingKey() {
        if (page._pendingKeyIndex < 0) return
        var url = ("" + message.attachmentModel.url(page._pendingKeyIndex))
        if (url === "") return
        var idx = page._pendingKeyIndex
        page._pendingKeyIndex = -1
        page._awaitingKeyFlow = true
        Gpg.inspectKeyFileForImport(url.indexOf("file://") === 0 ? url.substring(7) : url,
                                    "" + message.fromAddress)
    }

    // Build the header view from the ALREADY-LOADED EmailMessage properties.
    // IMPORTANT: do NOT call into the plugin to load the message again — loading
    // a QMailMessage in the plugin (as Gpg.messageHeaders did) triggers a QMF
    // re-render storm that freezes the app. These QML properties are free.
    function _encName(s) {
        switch (s) {
        case EmailMessage.NoDigitalEncryption: return "none"
        case EmailMessage.Encrypted: return "encrypted (PGP/MIME)"
        case EmailMessage.Decrypting: return "decrypting"
        case EmailMessage.DecryptionFailure: return "decryption failed"
        default: return "" + s
        }
    }
    function _sigName(s) {
        switch (s) {
        case EmailMessage.NoDigitalSignature: return "none"
        case EmailMessage.SignedValid: return "valid"
        case EmailMessage.SignedInvalid: return "INVALID"
        case EmailMessage.SignedExpired: return "expired key"
        case EmailMessage.SignedMissing: return "public key missing"
        case EmailMessage.SignedFailure: return "check failed"
        case EmailMessage.SignedUnchecked: return "unchecked"
        default: return "" + s
        }
    }
    // Recipients the sender put UNDER the encryption (protected headers). For a
    // blind copy this is the only place the other recipients appear: the outer
    // To: of such a copy names only its own recipient, because the mail server
    // delivers by exactly those headers. Empty for mail without protected headers.
    property string _protectedTo: ""
    // True when the outer headers name nobody the protected ones name: this copy
    // was addressed elsewhere and reached us as a blind copy.
    property bool _isBlindCopy: false
    // The real subject when the sender protected it: encrypted mail from this app
    // (and from other clients) carries "..." in the visible header and the true
    // subject inside. Everything that shows a subject uses this when it is set.
    property string _protectedSubject: ""
    readonly property string _shownSubject: _protectedSubject !== "" ? _protectedSubject
                                            : (message.subject !== "" ? message.subject : "")
    // Whom the message was addressed to. The protected value wins over the visible
    // header, as the specification requires ("the MUA SHOULD render the protected
    // value, and ignore any unprotected counterparts") — and it is the truthful
    // one: the visible To: of a blind copy names only its own recipient, because
    // the mail server delivers by exactly that header. Showing it would claim we
    // were the addressee when we were not.
    // Every address this message puts on screen — sender first, then the
    // recipients as shown. Feeds the long-press menu that remembers one.
    // It has to live on the Page: declared inside the content Column it became
    // a method of that Column, and "page._addressesHere is not a function" is
    // exactly what the log said.
    function _addressesHere() {
        var out = []
        var from = ("" + message.fromAddress).trim()
        if (from !== "") out.push(from)
        var rest = ("" + page._shownTo).split(/[,;]/)
        for (var i = 0; i < rest.length && out.length < 10; ++i) {
            var a = rest[i].replace(/^.*</, "").replace(/>.*$/, "").trim()
            if (a.indexOf("@") < 1) continue
            var dup = false
            for (var d = 0; d < out.length; ++d)
                if (out[d].toLowerCase() === a.toLowerCase()) { dup = true; break }
            if (!dup) out.push(a)
        }
        return out
    }

    // Bumped when the remembered list changes from this page, so the long-press
    // menu re-reads it.
    property int _rememberRev: 0

    // Cheap check — the remembered list is a small file we hold in memory. The
    // other places an address may be known (keys, certificates, address book)
    // cost a lookup each and are named in the dialog, not in the menu.
    function _isRemembered(address) {
        var a = ("" + address).trim().toLowerCase()
        if (a.indexOf("@") < 1) return false
        var mine = Gpg.rememberedAddresses()
        for (var i = 0; i < mine.length; ++i)
            if (("" + mine[i].address).trim().toLowerCase() === a) return true
        return false
    }

    readonly property string _shownTo: _protectedTo !== "" ? _protectedTo
                                       : (message.to ? message.to.join(", ") : "")
    function _readProtectedHeaders() {
        page._protectedTo = ""
        page._isBlindCopy = false
        var h = Gpg.protectedHeaders()
        if (!h) return
        if (h["subject"]) page._protectedSubject = "" + h["subject"]
        var shown = []
        if (h["to"]) shown.push("" + h["to"])
        if (h["cc"]) shown.push("" + h["cc"])
        if (shown.length === 0) return
        page._protectedTo = shown.join(", ")
        // Open copy: the outer recipients appear among the protected ones, so the
        // two agree. Blind copy: no overlap — we are named nowhere in this message.
        var prot = Roles.addressList(shown)
        var outer = Roles.addressList(_visibleRecipients())
        for (var i = 0; i < outer.length; ++i)
            if (prot.indexOf(outer[i]) >= 0) return
        page._isBlindCopy = true
    }

    // Recipients this message admits to in its headers. The encryption info
    // pages compare the actual recipient keys against this: whatever is
    // encrypted to somebody who is in neither list arrived as a blind copy.
    // Bcc is deliberately NOT included — for a received message it is empty
    // anyway (the sending MTA strips it), and for our own Sent copy the blind
    // recipients should stay flagged as blind.
    // What the encryption-info pages compare the recipient keys against. Once the
    // message is decrypted the PROTECTED recipients are the truthful audience —
    // against the outer headers a blind copy would classify ITS OWN recipient as
    // "listed in To/Cc", which is exactly backwards. Before decryption the outer
    // headers are all we have.
    function _infoRecipients() {
        return page._protectedTo !== "" ? [page._protectedTo] : _visibleRecipients()
    }

    function _visibleRecipients() {
        var out = []
        if (message.to) out = out.concat(message.to)
        if (message.cc) out = out.concat(message.cc)
        return out
    }

    function _headerText() {
        var L = []
        L.push("From: " + (message.fromDisplayName !== "" ? message.fromDisplayName + " " : "")
               + "<" + message.fromAddress + ">")
        if (page._shownTo !== "") L.push("To: " + page._shownTo)
        if (page._protectedTo === "" && message.cc && message.cc.length > 0)
            L.push("Cc: " + message.cc.join(", "))
        if (message.bcc && message.bcc.length > 0) L.push("Bcc: " + message.bcc.join(", "))
        if (message.replyTo && ("" + message.replyTo) !== "") L.push("Reply-To: " + message.replyTo)
        L.push("Subject: " + page._shownSubject)
        L.push("Date: " + Format.formatDate(message.date, Formatter.Timepoint))
        if (message.inReplyTo && ("" + message.inReplyTo) !== "") L.push("In-Reply-To: " + message.inReplyTo)
        L.push("Attachments: " + message.numberOfAttachments)
        L.push("Size: " + message.size + " bytes")

        // Encryption: native PGP/MIME, or an inline ciphertext block, else none.
        var enc = message.encryptionStatus === EmailMessage.Encrypted ? "PGP/MIME"
                  : page._bodyHasPgp ? "inline PGP" : "none"
        L.push("Encryption: " + enc)

        // Signature: only known AFTER decryption for encrypted mails.
        var sig
        if (page._isDecrypted) {
            sig = page._sigResult !== "" ? page._sigResult : "none"
        } else if (page._isEncrypted) {
            sig = "decrypt first"
        } else if (page._bodyHasSignedBlock) {
            sig = "inline PGP signature — verify first"
        } else if (page._hasNativeSig) {
            sig = _sigName(message.signatureStatus)
        } else {
            sig = "none"
        }
        L.push("Signature: " + sig)
        return L.join("\n")
    }

    function signatureText() {
        // After our own decryption we know the real signature state — built from
        // the typed result, so a revoked key cannot hide behind neutral wording.
        if (page._isDecrypted) {
            switch (page._sigStatus) {
            case "":            return ""
            case "good":        return page._sigFromMatches
                                       ? qsTr("✓ Good signature from %1").arg(page._sigWho())
                                       : qsTr("⚠ Good signature, but from %1 — NOT the sender's address (%2)")
                                         .arg(page._sigWho()).arg("" + message.fromAddress)
            case "bad":         return qsTr("⚠ BAD signature — this message was altered or forged.")
            case "nokey":       return qsTr("Signed, but the signer's key is missing — cannot verify.")
            case "revoked":     return qsTr("⚠ Signed with a REVOKED key (%1) — the owner withdrew it.").arg(page._sigWho())
            case "key-expired": return qsTr("Signed with an EXPIRED key (%1).").arg(page._sigWho())
            case "sig-expired": return qsTr("The signature has expired (%1).").arg(page._sigWho())
            default:            return qsTr("The signature could not be checked.")
            }
        }
        // Encrypted but not yet decrypted: the signature is inside the ciphertext.
        if (page._isEncrypted) return qsTr("Signature: decrypt first")
        // A signature the platform checked itself. Its verdict comes from the
        // system's own old GnuPG and keyring, over a copy of the message its
        // store did not keep as it was sent — not a verdict SF-Mail can stand
        // behind, so it is never shown as one. (QMF's Failure/Unchecked on
        // plain unsigned mails are ignored as before.)
        switch (message.signatureStatus) {
        case EmailMessage.SignedValid:
        case EmailMessage.SignedInvalid:
        case EmailMessage.SignedExpired:
        case EmailMessage.SignedMissing:
            return qsTr("Signed (OpenPGP). SF-Mail cannot check this signature here: the device's mail storage does not keep the signed part exactly as it was sent.")
        default: return ""
        }
    }
    function signatureColor() {
        if (page._isDecrypted) {
            switch (page._sigStatus) {
            case "good":    return page._sigFromMatches ? "#4caf50" : "#ffa030"
            case "bad":
            case "revoked": return "#ff6b6b"
            case "key-expired":
            case "sig-expired": return "#ffa030"
            default:        return Theme.secondaryColor
            }
        }
        return Theme.secondaryColor
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: col.height + Theme.paddingLarge

        PullDownMenu {
            // NB: Reply and Delete are deliberately swapped vs. the usual order
            // (Delete on top, Reply at the bottom) — per user preference.
            MenuItem {
                text: qsTr("Delete")
                onClicked: {
                    // Just the remorse timer (with undo) — the extra confirm dialog
                    // was one tap too many.
                    var mid = page.messageId
                    remorsePopup.execute(qsTr("Deleting message"), function() {
                        if (page.status !== PageStatus.Active || !Qt.application.active) {
                            // Leaving the page aborts the countdown; Silica would
                            // otherwise run the action on PageStatus.Deactivating.
                            return
                        }
                        // Announce it, so the store's removal signal is not
                        // reported to the user as a server-side disappearance.
                        Gpg.noteOwnDelete(mid)
                        emailAgent.deleteMessage(mid)
                        pageStack.pop()
                    })
                }
            }
            MenuItem {
                // No remorse: a move is undone by moving back, unlike a delete.
                // The account comes from the message so this also works when the
                // reader was opened from the combined inbox.
                text: qsTr("Move to folder…")
                onClicked: {
                    var mid = page.messageId
                    var acc = emailAgent.accountIdForMessage(mid)
                    var picker = pageStack.push(
                                Qt.resolvedUrl("FolderPickerPage.qml"),
                                { accountId: acc,
                                  excludeFolderId: emailAgent.folderIdForMessage(mid) })
                    picker.folderPicked.connect(function(folderId) {
                        emailAgent.moveMessage(mid, folderId)
                        if (pageStack.currentPage === page) {
                            // The message is no longer in the folder behind this
                            // page, so do not leave the reader sitting on it.
                            pageStack.pop()
                        }
                    })
                }
            }
            MenuItem {
                text: qsTr("Show header")
                onClicked: pageStack.push(Qt.resolvedUrl("HeaderPage.qml"),
                                          { messageId: page.messageId })
            }
            MenuItem {
                text: qsTr("Encryption info")
                onClicked: {
                    if (page._smimeKind !== "") {
                        // S/MIME → show S/MIME certs (NOT PGP). No passphrase prompt:
                        // recipient certs + CA chains need none, and the signature
                        // certs are taken from an earlier decrypt of this message
                        // (like PGP, where decrypting once is enough).
                        pageStack.push(Qt.resolvedUrl("SmimeInfoPage.qml"),
                                       { info: Smime.messageCertInfo(page.messageId, ""),
                                         senderEmail: ("" + message.fromAddress),
                                         visibleAddresses: page._infoRecipients() })
                    } else if (message.encryptionStatus === EmailMessage.Encrypted) {
                        page._ensureEncPart("inspect", "")        // PGP/MIME (lädt Teil ggf. nach)
                    } else if (page._bodyHasPgp) {
                        pageStack.push(Qt.resolvedUrl("CryptoInfoPage.qml"),
                                       { info: Gpg.encryptionInfo(page._body),
                                         senderEmail: ("" + message.fromAddress),
                                         visibleAddresses: page._infoRecipients(),
                                         importKey: function() { return page._importKeyFromMessage() } })  // inline PGP
                    } else {
                        // Not encrypted at all.
                        pageStack.push(Qt.resolvedUrl("SmimeInfoPage.qml"),
                                       { info: { unencrypted: true, format: "Unencrypted" } })
                    }
                }
            }
            MenuItem {
                // Direct entry for importing a public key the sender attached/inlined
                // (works even when the mail is already decryptable, unlike the
                // "Encryption info" path which only surfaces MISSING recipient keys).
                visible: page._hasImportableKey
                text: qsTr("Import sender's key")
                onClicked: {
                    var r = page._importKeyFromMessage()
                    if (r && r.length > 0) page._topNotice = r   // "" → wait for dialog/importFinished
                }
            }
            MenuItem {
                // Resolve the chicken/egg: from an S/MIME mail, reach cert management
                // to install your own .p12 (needed to decrypt) or import certificates.
                visible: page._smimeKind !== ""
                text: qsTr("S/MIME certificates…")
                onClicked: pageStack.push(Qt.resolvedUrl("SmimeCertsPage.qml"))
            }
            MenuItem {
                text: qsTr("Download full message")
                onClicked: {
                    page._topNotice = qsTr("Downloading the full message…")
                    dlNoticeTimer.restart()
                    message.downloadMessage()
                }
            }
            MenuItem {
                text: qsTr("Forward")
                onClicked: page._forward()
            }
            MenuItem {
                text: qsTr("Reply")
                onClicked: {
                    // Match the reply's crypto to the RECEIVED mail: S/MIME mail →
                    // S/MIME reply; PGP mail → PGP (inline → inline, else MIME); plain
                    // → plain. The composer's type is fixed (no manual choice on reply).
                    var smime = page._smimeKind !== ""
                    var enc = smime || (message.encryptionStatus === EmailMessage.Encrypted) || page._bodyHasPgp
                    var fmt = (message.encryptionStatus === EmailMessage.Encrypted) ? "mime"
                              : (page._bodyHasPgp ? "inline" : "mime")
                    pageStack.push(Qt.resolvedUrl("ComposerPage.qml"),
                                   { replyTo: message.fromAddress,
                                     subjectPrefill: "Re: " + page._shownSubject,
                                     encryptReply: enc, replyFormat: fmt,
                                     replyAccountId: message.accountId,
                                     cryptoKind: smime ? "smime" : "pgp",
                                     cryptoKindFixed: true })
                }
            }
        }

        RemorsePopup { id: remorsePopup }

        Column {
            id: col
            width: page.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: page._shownSubject !== "" ? page._shownSubject : qsTr("(no subject)")
            }

    // Transient info line (key import / download status).
            Label {
                visible: page._topNotice !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.WordWrap
                text: page._topNotice
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
            }

            // Long-pressing the sender block offers to remember one of the
            // addresses it shows. Collecting them by hand is the point: the
            // list then holds what the user chose, not everything that ever
            // arrived.
            ListItem {
                width: parent.width
                contentHeight: senderCol.height + Theme.paddingSmall
                menu: ContextMenu {
                    Repeater {
                        model: page._addressesHere()
                        MenuItem {
                            // _rememberRev is what makes the label follow the
                            // list: without it the text would keep saying
                            // "Remember" after the address was added.
                            text: (page._rememberRev, page._isRemembered(modelData))
                                  ? qsTr("%1 is already remembered").arg(modelData)
                                  : qsTr("Remember %1").arg(modelData)
                            // Ask first: a long press is easy to trigger by
                            // accident, and a list that fills itself behind the
                            // user's back is the opposite of a list they chose.
                            // The dialog also names the places that already hold
                            // the address, so a second copy is a decision.
                            onClicked: {
                                var addr = "" + modelData
                                if (page._isRemembered(addr)) {
                                    // Nothing left to add here — show the entry
                                    // instead, where it can be edited or dropped.
                                    pageStack.push(Qt.resolvedUrl("RememberedAddressesPage.qml"))
                                    return
                                }
                                var nm = (addr.toLowerCase()
                                          === ("" + message.fromAddress).toLowerCase())
                                         ? ("" + message.fromDisplayName) : ""
                                var dlg = pageStack.push(Qt.resolvedUrl("RememberAddressDialog.qml"), {
                                    address: addr,
                                    entryName: nm
                                })
                                dlg.accepted.connect(function() {
                                    if (Gpg.rememberAddress(addr, nm)) {
                                        page._topNotice = qsTr("Address remembered")
                                        page._rememberRev = page._rememberRev + 1
                                    }
                                })
                            }
                        }
                    }
                    MenuItem {
                        text: qsTr("Remembered addresses")
                        onClicked: pageStack.push(Qt.resolvedUrl("RememberedAddressesPage.qml"))
                    }
                }
            Column {
                id: senderCol
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    text: message.fromDisplayName !== "" ? message.fromDisplayName : message.fromAddress
                    color: Theme.highlightColor
                }
                Label {
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                    text: qsTr("to") + " " + page._shownTo
                }
                // We are the blind copy: the address the mail server delivered to
                // is ours, and it appears in no header the other recipients see.
                // Saying so completes the picture the protected "to" line starts.
                Label {
                    visible: page._isBlindCopy
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: "#ffa726"
                    text: qsTr("bcc") + " " + (message.to ? message.to.join(", ") : "")
                          + " — " + qsTr("hidden from the other recipients")
                }
                Label {
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                    text: Format.formatDate(message.date, Formatter.Timepoint)
                }
            }
            }

            // --- Krypto-Banner ---------------------------------------------
            Rectangle {
                visible: message.encryptionStatus !== EmailMessage.NoDigitalEncryption
                         || page._hasNativeSig || page.signatureText() !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: cryptoCol.height + 2 * Theme.paddingMedium
                radius: Theme.paddingSmall
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.15)

                Column {
                    id: cryptoCol
                    y: Theme.paddingMedium
                    x: Theme.paddingMedium
                    width: parent.width - 2 * Theme.paddingMedium
                    spacing: Theme.paddingSmall

                    Label {
                        visible: message.encryptionStatus !== EmailMessage.NoDigitalEncryption
                        width: parent.width
                        wrapMode: Text.WordWrap
                        font.pixelSize: Theme.fontSizeSmall
                        text: message.encryptionStatus === EmailMessage.Encrypted ? qsTr("Encrypted message")
                              : message.encryptionStatus === EmailMessage.Decrypting ? qsTr("Decrypting…")
                              : message.encryptionStatus === EmailMessage.DecryptionFailure ? qsTr("Decryption failed")
                              : qsTr("Encrypted")
                        color: message.encryptionStatus === EmailMessage.DecryptionFailure ? "#ff6b6b" : Theme.primaryColor
                    }
                    Label {
                        visible: message.encryptionStatus !== EmailMessage.NoDigitalEncryption
                        width: parent.width
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                        text: qsTr("Format: PGP/MIME")
                    }
                    Label {
                        visible: page.signatureText() !== ""
                        width: parent.width
                        wrapMode: Text.WordWrap
                        font.pixelSize: Theme.fontSizeSmall
                        text: page.signatureText()
                        color: page.signatureColor()
                    }
                    Button {
                        visible: message.encryptionStatus === EmailMessage.Encrypted && page._inlinePlain === ""
                        text: qsTr("Decrypt")
                        onClicked: page._decryptPrompt()
                    }
                }
            }

            // --- Inline-PGP-Banner (Body enthält einen PGP-Block) ----------
            Rectangle {
                visible: (page._bodyHasPgp || page._bodyHasSignedBlock)
                         && message.encryptionStatus === EmailMessage.NoDigitalEncryption
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: inlineCol.height + 2 * Theme.paddingMedium
                radius: Theme.paddingSmall
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.15)

                Column {
                    id: inlineCol
                    y: Theme.paddingMedium; x: Theme.paddingMedium
                    width: parent.width - 2 * Theme.paddingMedium
                    spacing: Theme.paddingSmall
                    Label {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        font.pixelSize: Theme.fontSizeSmall
                        text: page._inlineInfo !== "" ? page._inlineInfo
                              : page._bodyHasPgp ? qsTr("Inline PGP message")
                                                 : qsTr("Inline PGP signature")
                        color: Theme.primaryColor
                    }
                    Label {
                        width: parent.width
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                        text: qsTr("Format: Inline PGP")
                    }
                    Button {
                        visible: page._inlinePlain === ""
                        text: page._bodyHasPgp ? qsTr("Decrypt") : qsTr("Verify")
                        // Decrypt is tried without a passphrase first (a protected
                        // key asks for it); a signature needs none at all.
                        onClicked: {
                            page._awaitingCrypto = true
                            Gpg.decryptText(page._body, "")
                        }
                    }
                }
            }

            // --- S/MIME (PKI) banner ---------------------------------------
            Rectangle {
                visible: page._smimeKind !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: smimeCol.height + 2 * Theme.paddingMedium
                radius: Theme.paddingSmall
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.15)
                Column {
                    id: smimeCol
                    y: Theme.paddingMedium; x: Theme.paddingMedium
                    width: parent.width - 2 * Theme.paddingMedium
                    spacing: Theme.paddingSmall
                    Label {
                        width: parent.width; wrapMode: Text.WordWrap
                        font.pixelSize: Theme.fontSizeSmall
                        color: Theme.primaryColor
                        text: page._smimeInfo !== "" ? page._smimeInfo
                              : page._smimeKind === "encrypted" ? qsTr("Encrypted S/MIME message")
                                                                : qsTr("S/MIME message with a signature")
                    }
                    // The verification result — never a claim derived from the
                    // message's own headers.
                    Label {
                        // "none": nothing signed (e.g. encrypted only) — no line.
                        visible: page._smimeSigStatus !== "" && page._smimeSigStatus !== "none"
                        width: parent.width; wrapMode: Text.WordWrap
                        font.pixelSize: Theme.fontSizeSmall
                        color: page._smimeSigColor()
                        text: {
                            switch (page._smimeSigStatus) {
                            case "good":
                                return page._smimeFromMatches
                                       ? qsTr("✓ Valid signature from %1").arg(page._smimeSigWho())
                                       : qsTr("⚠ Good signature, but from %1 — NOT the sender's address (%2)")
                                         .arg(page._smimeSigWho()).arg("" + message.fromAddress)
                            case "multiple":
                                return qsTr("Signed with several different certificates. SF-Mail shows only a single signature as valid — check the message by other means.")
                            case "good-untrusted":
                                return qsTr("Signature is mathematically valid (%1), but you have not trusted the authority that issued the certificate.").arg(page._smimeSigWho())
                            case "bad":
                                return qsTr("⚠ INVALID signature — this message was altered after signing, or the signature is forged.")
                            case "nocert":
                                return qsTr("Signed, but the signer's certificate is missing — the signature cannot be checked.")
                            case "unverifiable":
                                return qsTr("Signed, but this device's mail storage no longer holds the message exactly as it was sent — the signature cannot be checked here. This says nothing about whether the message is genuine.")
                            default:
                                return qsTr("The signature could not be checked.")
                            }
                        }
                    }
                    Label {
                        visible: page._smimeKind === "signed" && page._smimeSigStatus === ""
                        width: parent.width; wrapMode: Text.WordWrap
                        font.pixelSize: Theme.fontSizeSmall
                        color: Theme.secondaryColor
                        text: qsTr("Signature not checked yet.")
                    }
                    Label {
                        width: parent.width; font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                        text: qsTr("Format: S/MIME (PKI)")
                    }
                    // Encrypted: decrypting also learns the sender's certificate.
                    Button {
                        visible: page._smimeKind === "encrypted" && page._smimePlain === ""
                        text: qsTr("Decrypt")
                        // Without a passphrase first; a protected key asks.
                        onClicked: Smime.decryptMessage(page.messageId, "")
                    }
                    // Only shown when the sender's cert is NOT yet in the store
                    // (checked on open for signed mails, after Decrypt for encrypted).
                    Button {
                        visible: page._smimeImportNeeded
                        text: qsTr("Import sender's certificate")
                        onClicked: {
                            // Encrypted mail → certs were stashed during Decrypt;
                            // signed mail → read them from the message now. Either
                            // way the user sees them before anything is stored.
                            if (page._smimeKind === "encrypted") page._pushCertImport("pending", "")
                            else page._pushCertImport("message", "" + page.messageId)
                        }
                    }
                }
            }

            // --- Calendar invitation ----------------------------------------
            Rectangle {
                visible: page._hasInvite
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: visible ? inviteCol.height + 2 * Theme.paddingMedium : 0
                radius: Theme.paddingSmall
                color: Theme.rgba(Theme.highlightBackgroundColor, 0.15)

                Column {
                    id: inviteCol
                    x: Theme.paddingMedium
                    y: Theme.paddingMedium
                    width: parent.width - 2 * Theme.paddingMedium
                    spacing: Theme.paddingSmall

                    Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeSmall
                        color: page._inviteCancelled ? "#ffa726" : Theme.highlightColor
                        text: page._inviteTitle()
                    }
                    Label {
                        visible: !page._inviteOpen
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeSmall
                        color: Theme.secondaryColor
                        text: qsTr("Its content is not on the device yet. If it does not appear, pull down and choose “Download full message”.")
                    }
                    Label {
                        visible: text !== ""
                        width: parent.width
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        text: page._invite.summary ? "" + page._invite.summary : ""
                    }
                    Label {
                        visible: text !== ""
                        width: parent.width
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        font.pixelSize: Theme.fontSizeSmall
                        text: page._inviteOpen ? page._inviteWhen() : ""
                    }
                    Label {
                        visible: page._invite.recurring === true || page._invite.occurrence === true
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                        text: page._invite.recurring === true
                              ? qsTr("Repeating event — an answer applies to the whole series.")
                              : qsTr("A single date of a repeating event.")
                    }
                    Label {
                        visible: text !== ""
                        width: parent.width
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        font.pixelSize: Theme.fontSizeSmall
                        color: Theme.secondaryColor
                        text: page._invite.location ? "" + page._invite.location : ""
                    }
                    Label {
                        visible: page._invite.organizer ? true : false
                        width: parent.width
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                        text: qsTr("Organizer: %1").arg(
                                  (page._invite.organizerName && page._invite.organizerName !== page._invite.organizer
                                   ? page._invite.organizerName + " " : "")
                                  + "<" + page._invite.organizer + ">")
                    }
                    Label {
                        visible: page._inviteCancelled
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                        text: qsTr("If the event is in your calendar, remove it there.")
                    }
                    Label {
                        visible: page._inviteAnswerable && page._inviteAnswered !== ""
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeSmall
                        color: Theme.highlightColor
                        text: qsTr("Your last answer: %1").arg(page._answerText(page._inviteAnswered))
                    }
                    ButtonLayout {
                        visible: page._inviteAnswerable
                        width: parent.width
                        Button {
                            text: qsTr("Accept")
                            enabled: !page._inviteSending
                            onClicked: page._answerInvite("ACCEPTED")
                        }
                        Button {
                            text: qsTr("Tentative")
                            enabled: !page._inviteSending
                            onClicked: page._answerInvite("TENTATIVE")
                        }
                        Button {
                            text: qsTr("Decline")
                            enabled: !page._inviteSending
                            onClicked: page._answerInvite("DECLINED")
                        }
                        Button {
                            text: qsTr("Suggest another time")
                            onClicked: page._proposeOtherTime()
                        }
                    }
                    Button {
                        visible: page._inviteOpen && !page._inviteCancelled && page._invite.method !== "REPLY"
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("Open in calendar")
                        onClicked: page._openInvite()
                    }
                }
            }

            // --- "Simple HTML" toggle (HTML mails, decrypted ones included) --
            BackgroundItem {
                visible: page._hasHtml
                width: parent.width
                height: Theme.itemSizeExtraSmall
                onClicked: { page._selecting = false; page._showHtml = !page._showHtml }
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    text: page._showHtml
                          ? qsTr("Show plain text")
                          : qsTr("Show simple HTML (no external content loaded)")
                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeSmall
                }
            }

            // --- Body ------------------------------------------------------
            // Press and hold switches the text into a selectable copy (see
            // _startSelect); what gets selected goes to the clipboard.
            Item {
                visible: page._selecting
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: visible ? Math.max(selectHint.height, selectDone.height) : 0
                Label {
                    id: selectHint
                    anchors { left: parent.left; right: selectDone.left; rightMargin: Theme.paddingMedium
                              verticalCenter: parent.verticalCenter }
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryHighlightColor
                    text: qsTr("Selected text is copied to the clipboard.")
                }
                Button {
                    id: selectDone
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    preferredWidth: Theme.buttonWidthExtraSmall
                    text: qsTr("Done")
                    onClicked: page._selecting = false
                }
            }
            Item {
                id: bodyBox
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: page._selecting && selectLoader.item ? selectLoader.item.height : bodyLabel.height

                Label {
                    id: bodyLabel
                    visible: !page._selecting
                    width: parent.width
                    wrapMode: Text.Wrap
                    textFormat: page._htmlShown ? Text.RichText : Text.PlainText
                    text: page._htmlShown ? page._simpleHtml(page._htmlSrc)
                        : page._plainShown() !== "" ? page._plainShown()
                        : page._hasInvite ? ""
                        : qsTr("(empty — pull down to download)")
                    color: Theme.primaryColor
                    // The mail's own colours are stripped, so the links need ours.
                    linkColor: Theme.highlightColor
                    // HTML uses our readable base size (the mail's own tiny sizes were
                    // stripped); plain text keeps the compact size.
                    font.pixelSize: page._htmlShown ? Theme.fontSizeMedium : Theme.fontSizeSmall
                }
                // Lies over the label, so links are resolved here rather than by
                // the label itself.
                MouseArea {
                    anchors.fill: bodyLabel
                    enabled: !page._selecting
                    onClicked: {
                        var link = bodyLabel.linkAt(mouse.x, mouse.y)
                        if (link) Qt.openUrlExternally(link)
                    }
                    onPressAndHold: page._startSelect(mouse.x, mouse.y)
                }
                Loader {
                    id: selectLoader
                    active: page._selecting
                    width: parent.width
                    sourceComponent: selectComponent
                }
            }
            Component {
                id: selectComponent
                // A read-only TextArea: Silica's own selection — press and hold
                // picks a word, the handles widen it, and every selection is
                // copied. Margins cleared so the text sits exactly where the
                // label had it (the editor is paddingSmall narrower than the area).
                TextArea {
                    width: bodyBox.width + Theme.paddingSmall
                    textLeftMargin: 0
                    textRightMargin: 0
                    textTopMargin: 0
                    labelVisible: false
                    readOnly: true
                    focusOnClick: true
                    autoScrollEnabled: false
                    color: Theme.primaryColor
                    font.pixelSize: Theme.fontSizeSmall
                    text: page._selectText
                    // No blinking cursor in read-only text. cursorColor must stay:
                    // Silica paints the selection handles in it.
                    Component.onCompleted: _editor.cursorDelegate = noCursor
                    // Tapping anywhere outside the text ends the selection.
                    onActiveFocusChanged: if (!activeFocus) selectEndTimer.restart()
                }
            }
            Component {
                id: noCursor
                Item {}
            }
            Timer {
                id: selectEndTimer
                interval: 300
                onTriggered: if (selectLoader.item && !selectLoader.item.activeFocus) page._selecting = false
            }

            // --- Großer-Anhang-Banner: interaktiv statt starrer Fehlermeldung ---
            Rectangle {
                visible: page._oversized
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: obCol.height + 2 * Theme.paddingMedium
                radius: Theme.paddingSmall
                color: Qt.rgba(1, 0.65, 0, 0.12)
                Column {
                    id: obCol
                    x: Theme.paddingMedium
                    y: Theme.paddingMedium
                    width: parent.width - 2 * Theme.paddingMedium
                    spacing: Theme.paddingSmall
                    Label {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        font.pixelSize: Theme.fontSizeSmall
                        color: Theme.highlightColor
                        text: qsTr("Unusually large attachment detected. Expecting a larger e-mail? You can load it once without the size limit.")
                    }
                    Button {
                        text: qsTr("Load without limit (15 min)")
                        onClicked: {
                            Gpg.liftSizeLimit()
                            page._oversized = false
                            page._decryptPrompt()
                        }
                    }
                }
            }

            // --- Entschlüsselte PGP/MIME-Anhänge ---------------------------
            Column {
                visible: page._mimeAttachments.length > 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: Theme.paddingSmall
                SectionHeader {
                    text: (message.encryptionStatus === EmailMessage.Encrypted
                           || page._bodyHasPgp || page._smimeKind !== "")
                          ? qsTr("Decrypted attachments (%1)").arg(page._mimeAttachments.length)
                          : qsTr("Attachments (%1)").arg(page._mimeAttachments.length)
                }
                Repeater {
                    model: page._mimeAttachments
                    delegate: Column {
                        width: parent.width
                        spacing: Theme.paddingSmall
                        // Inline-Vorschau für Bilder
                        Image {
                            visible: modelData.isImage
                            width: parent.width
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            source: modelData.isImage ? modelData.url : ""
                        }
                        ListItem {
                            id: decAtt
                            width: parent.width
                            contentHeight: Theme.itemSizeSmall
                            // This ListItem is NOT the delegate root (Column is), so
                            // child Label / ContextMenu must qualify with the id.
                            property string attUrl: "" + modelData.url
                            property string attSrc: modelData.path ? ("" + modelData.path) : ("" + modelData.url)
                            property string attName: "" + modelData.name
                            onClicked: openMenu()
                            menu: ContextMenu {
                                MenuItem {
                                    text: qsTr("Open with…")
                                    onClicked: page._openWith(decAtt.attSrc, decAtt.attName)
                                }
                                MenuItem {
                                    text: qsTr("Save as…")
                                    onClicked: page._saveAs(decAtt.attSrc, decAtt.attName)
                                }
                            }
                            Row {
                                x: Theme.paddingMedium
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - 2 * Theme.paddingMedium
                                spacing: Theme.paddingMedium
                                Label {
                                    width: parent.width - decSize.width - parent.spacing
                                    truncationMode: TruncationMode.Fade
                                    text: decAtt.attName
                                    font.pixelSize: Theme.fontSizeSmall
                                    color: Theme.highlightColor
                                }
                                Label {
                                    id: decSize
                                    text: page._fmtSize(modelData.size)
                                    font.pixelSize: Theme.fontSizeExtraSmall
                                    color: Theme.secondaryColor
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                        }
                    }
                }
            }

            // --- Plain attachments on SFOS 5.x (native attachmentModel) ----
            Column {
                visible: !!message.attachmentModel && message.numberOfAttachments > 0
                         && page._mimeAttachments.length === 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: Theme.paddingSmall
                SectionHeader { text: qsTr("Attachments (%1)").arg(message.numberOfAttachments) }
                Repeater {
                    model: message.attachmentModel
                    delegate: ListItem {
                        id: pAtt
                        width: parent.width
                        contentHeight: Theme.itemSizeSmall
                        property bool _dl: ("" + model.url) !== ""
                        property string attUrl: "" + model.url
                        property string attName: "" + model.displayName
                        // NB: there is NO "location" role on AttachmentListModel, so
                        // "model.location" is undefined → "undefined" → passing that to
                        // downloadAttachment segfaults QMF (see comment above). Use the
                        // proven location(i) method (same one _ensureEncPart uses); the
                        // location is static metadata, so a one-shot binding is fine.
                        property string attLoc: "" + message.attachmentModel.location(index)
                        onClicked: openMenu()
                        menu: ContextMenu {
                            // The model keeps reporting a path even after opening
                            // has removed the framework's download copy, so ask the
                            // file system instead of trusting the path — otherwise
                            // the second tap on the same attachment does nothing.
                            MenuItem {
                                text: qsTr("Open with…")
                                onClicked: {
                                    if (pAtt._dl && Gpg.fileExists(pAtt.attUrl))
                                        page._openWith(pAtt.attUrl, pAtt.attName)
                                    else page._startPlainAttachment(pAtt.attLoc, pAtt.attName, "open")
                                }
                            }
                            MenuItem {
                                text: qsTr("Save as…")
                                onClicked: {
                                    if (pAtt._dl && Gpg.fileExists(pAtt.attUrl))
                                        page._saveAs(pAtt.attUrl, pAtt.attName)
                                    else page._startPlainAttachment(pAtt.attLoc, pAtt.attName, "save")
                                }
                            }
                        }
                        Row {
                            x: Theme.paddingMedium
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - 2 * Theme.paddingMedium
                            spacing: Theme.paddingMedium
                            Label {
                                width: parent.width - pSize.width - parent.spacing
                                truncationMode: TruncationMode.Fade
                                text: pAtt.attName
                                font.pixelSize: Theme.fontSizeSmall
                            }
                            Label {
                                id: pSize
                                text: page._fmtSize(model.size)
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: Theme.secondaryColor
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }
            }

            // Fallback (SFOS 4.6 only): we couldn't parse the raw MIME yet (message
            // not fully downloaded) → tell the user how to load it.
            Column {
                visible: !message.attachmentModel && page._mimeAttachments.length === 0
                         && message.numberOfAttachments > 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                SectionHeader { text: qsTr("Attachments (%1)").arg(message.numberOfAttachments) }
                Label {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                    text: qsTr("Pull down “Download full message” to load the attachment(s).")
                }
            }
        }
        VerticalScrollDecorator { }
    }
}
