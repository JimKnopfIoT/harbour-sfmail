# harbour-sfmail

![harbour-sfmail](icon/preview-256.png)

**SF-Mail** is an unofficial, **security-friendly e-mail client** for **Sailfish OS** with **built-in OpenPGP and
S/MIME** — its goal is to make encrypted e-mail genuinely easy: encrypt, decrypt and sign mail
(PGP/MIME, inline PGP *and* S/MIME), including encrypted attachments. Accounts, folders and messages
come from the system mail database (QMF), so the app sits next to the stock mail app and shares its
accounts.

> **SF-Mail = Security Friendly mail.** The "SF" is *not* short for Sailfish — it stands for the goal
> of making security (PGP and S/MIME) friendly and easy to use.

## Screenshots

Demo data throughout: the people, addresses, keys and certificates shown here were invented for the pictures.

<table>
  <tr>
    <td align="center" width="17%"><img src="screenshots/01-accounts.png" width="172" alt="Accounts"><br><sub>Accounts</sub></td>
    <td align="center" width="17%"><img src="screenshots/02-inbox.png" width="172" alt="Inbox"><br><sub>Inbox</sub></td>
    <td align="center" width="17%"><img src="screenshots/03-encrypted.png" width="172" alt="Encrypted message"><br><sub>Encrypted message</sub></td>
    <td align="center" width="17%"><img src="screenshots/04-passphrase.png" width="172" alt="Passphrase"><br><sub>Passphrase</sub></td>
    <td align="center" width="17%"><img src="screenshots/05-decrypted.png" width="172" alt="Decrypted and signed"><br><sub>Decrypted and signed</sub></td>
    <td align="center" width="17%"><img src="screenshots/06-menu.png" width="172" alt="Message actions"><br><sub>Message actions</sub></td>
  </tr>
  <tr>
    <td align="center" width="17%"><img src="screenshots/07-encryption-info.png" width="172" alt="Encryption info"><br><sub>Encryption info</sub></td>
    <td align="center" width="17%"><img src="screenshots/08-header-check.png" width="172" alt="Header and sender check"><br><sub>Header and sender check</sub></td>
    <td align="center" width="17%"><img src="screenshots/09-smime-mail.png" width="172" alt="S/MIME message"><br><sub>S/MIME message</sub></td>
    <td align="center" width="17%"><img src="screenshots/10-smime-certs.png" width="172" alt="S/MIME certificates"><br><sub>S/MIME certificates</sub></td>
    <td align="center" width="17%"><img src="screenshots/11-pulley-menu.png" width="172" alt="Folder actions"><br><sub>Folder actions</sub></td>
    <td align="center" width="17%"><img src="screenshots/12-main-menu.png" width="172" alt="Main menu"><br><sub>Main menu</sub></td>
  </tr>
  <tr>
    <td align="center" width="17%"><img src="screenshots/13-about.png" width="172" alt="About"><br><sub>About</sub></td>
    <td align="center" width="17%"><img src="screenshots/14-pgp-keys.png" width="172" alt="PGP keys"><br><sub>PGP keys</sub></td>
    <td align="center" width="17%"><img src="screenshots/15-keys-menu.png" width="172" alt="Key actions"><br><sub>Key actions</sub></td>
    <td align="center" width="17%"><img src="screenshots/16-keygen.png" width="172" alt="Generate a key"><br><sub>Generate a key</sub></td>
    <td align="center" width="17%"><img src="screenshots/17-smime-menu.png" width="172" alt="Certificate actions"><br><sub>Certificate actions</sub></td>
    <td align="center" width="17%"><img src="screenshots/18-composer.png" width="172" alt="Writing a message"><br><sub>Writing a message</sub></td>
  </tr>
</table>

## Opening mail from notifications (changes a system file)

Tapping a "new mail" notification is delivered to whichever program **owns** the
D-Bus name `com.jolla.email.ui` — the QMF notification plugin has that target
compiled in, and the same name also carries `mailto:` links and "share via
e-mail". Out of the box that is the stock mail client, with no setting to
change it.

SF-Mail can take that name over, so taps, `mailto:` and sharing open in
SF-Mail. It answers the same requests as the stock client: open a message or a
mailbox, reply, compose, `mailto:` links, and files or text shared "by e-mail"
from other apps. Files from SF-Mail's own data (keys, caches, logs) are never
attached on another program's request. A switch controls this: *About → System → "Open mail
notifications in this app"*, on by default. Switching it off hands everything
back to the client that owned it before SF-Mail was installed — the D-Bus
activation entry points at a small dispatcher that reads this setting on every
activation.

This is a **system-wide change, not a per-app preference.** Installing the package:

- adds `/etc/sailjail/permissions/EmailUi.permission`, which is what allows the
  sandboxed app to own the name (the sandbox itself stays fully in place);
- rewrites `/usr/share/dbus-1/services/com.jolla.email.ui.service` so a tap also
  starts SF-Mail when it isn't running. **The original is kept** next to it as
  `com.jolla.email.ui.service.sfmail-orig`, and a package trigger re-applies the
  change after a `jolla-email` update.

**Undoing it** — turn the switch off, or `rpm -e harbour-sfmail`, which restores
the original file; either way mail notifications go back to the previous client. The stock client itself is never
modified, removed or disabled; it just no longer receives the tap while SF-Mail is
installed. (If both are running, whichever claimed the name first keeps it.)

**If you would rather not have this**, simply leave the switch off.

## Blind copies and encrypted subjects (visible to your recipients)

Encryption protects the body, not the envelope. SF-Mail closes two leaks that
follow from that — in ways your correspondents will notice.

**Blind copies.** A single encrypted message names **every** recipient key in the
clear: OpenPGP writes one key packet per recipient, S/MIME one `RecipientInfo` per
certificate. Anyone who receives such a message can read that list — so a blind copy
would only be blind in the headers. SF-Mail therefore sends **one message per audience**:
the open recipients get theirs, every blind copy gets its own, each encrypted only to
the keys that belong in it. No recipient learns of any other, not even how many there
were.

What you will notice:

- Sending to blind copies produces **one message per blind recipient** in *Sent*.
- A blind copy needs the recipient's key or certificate, like any other. Without it
  the message is **not sent** — SF-Mail never falls back to plain text silently.
- **Inline PGP cannot do this** (one armoured block, one message) and refuses a blind
  copy; use PGP/MIME.

**Encrypted subject.** A subject sent in the clear passes every server on the
way and often says more than the body. **PGP/MIME** mail therefore carries the real
subject **inside** the encryption ([protected
headers](https://datatracker.ietf.org/doc/html/draft-ietf-lamps-header-protection),
as other clients do) and shows `...` on the outside. The same mechanism carries the
recipients, so a blind copy still sees whom the message was addressed to.

This applies to PGP/MIME only. **Inline PGP and S/MIME send the subject in the
clear**, because their formats have no agreed place to hide it that the receiving
side would find.

The price is real and worth knowing before you use it:

- Clients that do not implement protected headers show `...`
  as the subject, and their replies come back as `Re: ...`.
- Server-side search and threading only ever see the placeholder.
- In the message list SF-Mail also shows `...` until the message is decrypted; the
  real subject appears when you open it.

Signed-only mail is unaffected — there is nothing to hide from someone who can read
the body anyway.

## Features

- Accounts + per-account folder list (swipe left in a mailbox), combined inbox
- Read / delete messages, raw header view with sender checks: SPF and DMARC are
  looked up via DNS when the header view opens, a From↔Return-Path mismatch is
  flagged, and an optional DNS blacklist check (pull down) sends the sender's IP
  and domain and the domains of links in the message. Nothing about you is sent
- HTML mail is drawn in the device theme: the colours a message brings are
  dropped, so text written for white paper stays readable on a dark screen, and
  remote images are never loaded (loading one would tell the sender you read it).
  Decrypted PGP and S/MIME mail gets the same HTML view
- **Forward** — the original goes along unchanged as a part of its own (HTML,
  embedded pictures and attachments as they were), after your own note; an
  encrypted message is forwarded decrypted and encrypted anew for the new
  recipients, and sending it unencrypted asks twice, as does a subject that
  was encrypted and would now go out readable. Inline PGP has no such original;
  its decrypted text goes into the new message
- **Search** (pull down in a mailbox) — the whole account, every folder, by
  sender, subject and message text; stored mail is searched as you type, the
  server only when you ask. The text of encrypted mail is not searchable, and a
  subject hidden by protected headers is only the placeholder to a search
- **Extended search** (pull down on the search page) — conditions on sender,
  recipient, subject and text, joined with "all" or "any". All but the text can
  be negated, and there can be one text condition. Narrowed by accounts, a date
  range and attachments (known only once a message's structure has been
  downloaded). The server is asked only for what it understands; everything but
  the text is checked again on the device. Of a text search the server hands
  over its newest 100 matches, so older ones may be missing
- **Calendar invitations** — the event is shown above the text (title, time, place,
  organizer), can be accepted, accepted tentatively or declined, and handed to the
  calendar app. The answer goes out as the invited address, aliases included, after
  a dialog that names both ends. Answers are not encrypted; for an encrypted
  invitation they leave out title, place and time — except for a single date of
  a repeating event, which has to be named. Another time is suggested by
  ordinary mail. An invitation inside a signed-only S/MIME message that travels
  as one piece is not recognised
- **Select and copy** message text — press and hold the text; the selection goes
  to the clipboard, links included
- Attachments (plain, PGP and S/MIME) with their size — **open with…** or
  **save as…** to a folder you pick; large attachments download on demand
- **Blind copies stay blind** — one message per audience, so no recipient can read
  the others off the encryption; encrypted subjects via protected headers (see above)
- **OpenPGP** — encrypt (+ optional sign), decrypt by tap (PGP/MIME and inline
  PGP; the passphrase is asked for only when the key has one), PGP/MIME sending (RFC 3156,
  `multipart/encrypted`) with attachments. Mail it decrypts and inline-signed
  text get a signature verdict: good, bad, key missing, revoked or expired, and a
  warning when the signing key does not carry the sender's address. Signed-only
  PGP/MIME mail is shown as signed but not judged
- **Easy key management** — **create** your own RSA-4096 key right in the app (a
  strong passphrase is enforced), import / export / details, **back up** the secret
  key, **extend** the expiry, **revoke** (a revocation certificate is created for
  you and saved to Documents — move it off the device, since anyone holding it
  can revoke your key; revoking is a deliberate two-step with confirmation), and
  **publish** to `keys.openpgp.org`. Keyserver lookup never auto-imports — it shows
  the fingerprint, you decide. When generating a key an equivalent `gpg` command
  line is shown, so you can see what is being made.
- **S/MIME** (aarch64 only, switch it on under *About*) — decrypt by tap, sign
  and/or encrypt outgoing mail (CMS, `application/pkcs7-mime`) with attachments.
  Signatures are **verified against your certificate store**, one signature at a
  time, and the result is what you see: valid; valid but from an authority you
  have not trusted; valid but from a certificate that does not carry the
  sender's address; signed by several different certificates (never shown as
  valid); invalid; or not checkable. **Signatures sent as a separate part — the
  form most other clients use — cannot be checked on the device**: the system's
  mail store keeps such messages taken apart and rewritten, and the app says so
  rather than guessing. Mail signed by SF-Mail travels as one piece and can be
  checked. Certificate management: **create** your own self-signed
  RSA-4096 certificate (with the `emailProtection` / `keyEncipherment` e-mail
  attributes), import your own `.p12`, **back it up** as a `.p12`, import a
  sender's certificate from a signed message — always through a dialog that shows
  subject, addresses, issuer and fingerprint first. Missing issuer certificates
  can be fetched on request (over HTTPS); nothing fetched becomes trusted by
  itself
- Crypto type follows the conversation: replies match the received mail
  (S/MIME → S/MIME, PGP → PGP, plain → plain); for a new message you only choose
  when both PGP and S/MIME are actually possible for sender and recipients
- 1-tap key import with safety checks — warns about revoked/expired keys, a key
  already present, a *different* key already stored for the address, and whether
  the key matches the sender's address; a block carrying several keys names all of
  them, because importing takes all of them; never imports without your
  confirmation, and refuses a block that carries a private key — from a message,
  only public keys are taken
- Recipient fields complete an address after two characters — from the addresses
  you remembered, from the keys and certificates you hold, and from the address
  book — next to an address-book picker per recipient and a per-recipient crypto
  hint (🔑 PGP / 📜 S/MIME / no key)
- **Remembered addresses** — press and hold the sender block of a message to keep
  an address, and edit or forget it on a page of its own. Before a second copy is
  made, the app names the places that already hold the address (address book, PGP
  key, S/MIME certificate); one already remembered is named as such instead of
  being offered again
- **Send from an alias** — the alias addresses configured for an account in the
  system settings can be picked as the sender, protected headers included
- **Mail that could not be sent stays visible** — the account page says how much
  is waiting, and it is retried on a schedule. A sign-in the system refused is
  not retried on its own; tap the notice once the account is fixed
- Localized folder names; the interface follows the device language
- **Key hygiene & privacy** — the bundled GnuPG agent is hardened so unlocked keys
  are not kept in memory between operations; passphrases never reach a command
  line and private keys are never written to disk unprotected; the process is not
  dumpable, so other programs cannot read its memory; after importing a key file
  you can have it securely deleted from the device; backups are passphrase-protected
  and the app reminds you to move them off-device
- **Decrypted mail is not kept** — while a decrypted message is open, it and its
  attachments lie unencrypted in the app's private folder and are removed when
  you leave the message. What you open in another app is copied to
  `~/Downloads/sfmail`. Both places are emptied when the app quits, or, if it was
  killed, the next time it starts. What stays on the device is the encrypted
  message, and the name of a verified signer for the message list. A **draft** or
  **template** is the exception: it keeps its text and subject in the clear, also
  for a message you are going to encrypt, and is stored like any other message.
  If the text comes from an encrypted message, the app says so before it saves.
  Attachments are not kept in either
- **The debug log is off** by default. While you switch it on under *About*, it
  holds diagnostic output including your account address and attachment file
  names, is copied to the system journal, is capped in size, and is meant for
  reporting a problem. With it off, the app keeps only crash and forced-exit
  markers and the mail-service failures listed under *When mail stops arriving*;
  none of them contains mail or addresses
- **32 languages**, following the device language, falling back to English. Some
  messages that come from the encryption engine itself (import and certificate
  details) are in English only. Only the German and English texts have been read
  by a native speaker; the rest are offered as they are. Corrections are welcome —
  see below
- **When mail stops arriving** (*About*) — a temporary page for a fault in the
  system's shared mail service, not in this app: after some days it can stop
  watching mailboxes for every account at once. The page shows the evidence and
  can restart that service. It will be removed once a system update carries the
  fix

## Trust model

Trust in SF-Mail is a decision made on the device, not one delegated to an
authority. The app is built for encrypted mail across trust boundaries — with
or without a CA on the other side — so it carries no PKI of its own:
identities you create yourself and identities you import stand on the same
footing, and each becomes trusted the moment you, having seen its
fingerprint, say so. This holds for S/MIME exactly as for PGP: a certificate
authority becomes an anchor for everything it signs only when you tick that box
in the import dialog, and your own identity is an anchor because you made it.
Importing your own `.p12` counts as that decision for the root certificates it
carries: they become anchors, because they are the chain of your own identity.
If your certificate comes from a public or company authority, everything that
authority signs will then verify as valid. Revocation lists belong to the delegated-trust world and are consequently not
consulted — a certificate withdrawn by its authority still verifies here.

## Why a bundled GnuPG

The system `gpg` on the target devices is too old to read modern keyrings
(`pubring.kbx` + `private-keys-v1.d`), so the app bundles a **maintained GnuPG
2.5** stack (2.5.25, with current libgcrypt/libksba/libassuan) under its own
prefix (`/usr/share/harbour-sfmail/gpg/…`). OpenPGP is driven through the
GpgME++/QGpgME C++ bindings (gpgme 1.18) in the app's plugin (`SFMail.Gpg`, QML
singleton `Gpg`); only S/MIME shells out to `gpgsm`/OpenSSL. The
app uses its **own keyring** at `~/.local/share/sfmail/harbour-sfmail/gnupg`,
entirely separate from the system keystore. S/MIME uses `gpgsm` from the same
bundled stack (plus OpenSSL for `.p12` handling and for signing) with its own store
under `~/.local/share/sfmail/harbour-sfmail/smime`.

## Build

Requires the Sailfish OS Platform SDK. Build the RPM per target:

```sh
# aarch64
mb2 -t SailfishOS-5.0.0.62-aarch64.default build
# armv7hl (SFOS 4.6)
mb2 -t SailfishOS-4.6.0.13-armv7hl.default build
```

RPMs are written to `RPMS/`. Install on the device with `pkcon install-local <rpm>`.

The extended search is a plugin of its own (`mailsearch/`) and part of the
standard build. To leave it out, add `--without search` to the build command;
the app then offers only the plain search and otherwise works unchanged. It is
also a template for an extension of your own: a separate QML plugin, a page
that uses it, and a check in the existing page that offers it only when the
plugin can be loaded.

**Which release runs where.** The aarch64 package needs **Sailfish OS 5.1 or
newer**: it bundles an OpenSSL build for the S/MIME plumbing, and that binary
needs the system libraries of 5.1. The armv7hl package is built against 4.6 and
carries no OpenSSL, so S/MIME is unavailable there by design; OpenPGP works
fully. A device running 5.2 uses the same aarch64 package.

## Translations

The interface ships in 32 languages under `src/translations/`. English and
German were written by hand; the others were prepared for this release and have
not yet been read by a native speaker.

If one of them is yours and something reads wrong, please say so — an issue with
"this line should say that" is enough, and the security wording matters most:
the lines stating whether a signature is valid, whether a certificate authority
is trusted, and what deleting a key destroys are a verdict the user acts on, so
they have to be as clear and as sharp as the English.

The bundled GnuPG binaries are checked in under `stack/stage-modern-aarch64/` and
`stack/stage-modern-armv7hl/` so the RPM builds out of the box. To rebuild the GnuPG
stack from the upstream tarballs in `stack/src/`, see `stack/build-stack.sh`.

## License

**GPL-3.0-or-later** — see [`LICENSE`](LICENSE).

The app bundles GnuPG and its libraries (GPL / LGPL) and an OpenSSL build
(Apache 2.0). Their licenses, versions and corresponding upstream source are
documented in [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md). The source
tarballs of GnuPG and its libraries are included under `stack/src/`, with their
SHA-256 digests recorded in `stack/build-stack.sh`; the patches applied to them
are in that script and in `stack/patches/`. The OpenSSL build is the operating
system's own.

The package carries `LICENSE` and `THIRD-PARTY-NOTICES.md`, and the app's
*About* page names the licence and links to this repository.

LLM assisted development
