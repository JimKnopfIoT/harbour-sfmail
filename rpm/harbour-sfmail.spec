# Keep the local machine name out of the RPM header (Build Host) — the
# released packages must not leak the build environment.
%global _buildhost reproducible-builder

# The GnuPG stack under /usr/share/%{name}/gpg is private to this app: its
# libraries must not be offered to the rest of the system, and what the app
# and plugin link from it is shipped here, not a system dependency.
%global __provides_exclude_from ^%{_datadir}/%{name}/.*$
%global __requires_exclude ^lib(gcrypt|gpg-error|assuan|ksba|npth|gpgme|gpgmepp|qgpgme)\\.so.*$

# Extended search plugin (combinable filters, several accounts), built by
# default. A build without it:
#   mb2 -t <target> build --without search
# The app then offers only the plain search and otherwise works unchanged.
%bcond_without search

Name:       harbour-sfmail
Summary:    E-mail client with built-in OpenPGP and S/MIME for Sailfish OS
Version:    0.8.26
Release:    1
Group:      Applications/Productivity
# The package bundles GnuPG (GPLv3+), the GPGME C++/Qt bindings (LGPLv2+),
# QGpgME (GPLv2+) and an OpenSSL build (ASL 2.0) — see THIRD-PARTY-NOTICES.md.
License:    GPLv3+ and LGPLv2+ and GPLv2+ and ASL 2.0
URL:        https://github.com/JimKnopfIoT/harbour-sfmail
Source0:    %{name}-%{version}.tar.bz2

BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Network)
BuildRequires:  pkgconfig(Qt5Sql)
BuildRequires:  pkgconfig(Qt5Concurrent)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(QmfClient)
BuildRequires:  pkgconfig(accounts-qt5)
BuildRequires:  pkgconfig(sailfishapp) >= 1.0.2
BuildRequires:  desktop-file-utils

Requires:   sailfishsilica-qt5 >= 0.10.9
Requires:   nemo-qml-plugin-email-qt5
# The plugin links the QMF client library directly (the send path builds the
# RFC 822 message itself). The library's package name carries its soname, so
# depend on the file rpm already tracks rather than on a package name.
Requires:   libqmfclient1-qt5
# Read-only access to the account settings, for the sender's alias addresses.
Requires:   libaccounts-qt5
# The bundled OpenSSL tool links the system libcrypto; rpm derives the exact
# soname dependency from the binary itself, so nothing has to be named here.
# S/MIME exists on aarch64 only, which is where that binary ships.

%description
A full e-mail client built on the Qt Messaging Framework (Nemo.Email), with
OpenPGP and S/MIME encryption and signing built in. It brings its own modern
GnuPG stack, because the one on the device is too old to read current keyrings.
S/MIME needs the bundled OpenSSL and is available on aarch64 only.

%prep
%setup -q -n %{name}-%{version}

%build
# Single source of truth for the version shown in-app: inject the spec version.
echo '#define SFMAIL_VERSION "%{version}"' > mailcrypto/sfmail_version.h
# Force the version TU to recompile so the new version is actually baked in
# (incremental in-source builds otherwise keep a stale GpgEngine.o).
touch mailcrypto/GpgEngine.cpp
%qmake5 %{?with_search:CONFIG+=sfmail_search}
make %{?_smp_mflags}

%install
rm -rf %{buildroot}
%qmake5_install

# Sailjail only lets a sandboxed app own <OrganizationName>.<ApplicationName>.
# Serving com.jolla.email.ui (what the notification plugin calls) therefore needs
# an explicit permission profile; the app's .desktop lists it as "EmailUi".
mkdir -p %{buildroot}%{_sysconfdir}/sailjail/permissions
install -m 644 rpm/EmailUi.permission \
    %{buildroot}%{_sysconfdir}/sailjail/permissions/EmailUi.permission

# Bundle the modern GnuPG stack under our OWN app prefix, so the sandbox
# (which hides other apps' /usr/share/<app>) can reach it. The bundled gpg's
# RPATH points at the old prefix; that path is absent here, so the loader falls
# back to LD_LIBRARY_PATH (set by the plugin) → our own gpg/lib.
# The stack is architecture-specific (cross-built per target).
%ifarch armv7hl armv7l
%define stackstage stack/stage-modern-armv7hl
%else
%define stackstage stack/stage-modern-aarch64
%endif
# The switchboard the D-Bus activation entry points at; the About → System
# switch writes the marker file it reads (absent = ON, see rpm/mailui-dispatch).
install -D -m 755 rpm/mailui-dispatch \
    %{buildroot}%{_datadir}/%{name}/bin/mailui-dispatch

mkdir -p %{buildroot}%{_datadir}/%{name}/gpg
cp -a %{stackstage}/usr/share/harbour-sfmail-pgp/bin \
      %{stackstage}/usr/share/harbour-sfmail-pgp/lib \
      %{stackstage}/usr/share/harbour-sfmail-pgp/libexec \
      %{stackstage}/usr/share/harbour-sfmail-pgp/share \
      %{buildroot}%{_datadir}/%{name}/gpg/

# --- Slim the bundled GnuPG stack -------------------------------------------
# Keep a NAMED list of what the app runs, and delete everything else. The list
# used to be the other way round — name what to remove — which meant every
# program a new GnuPG release added was shipped by default; the 2.5 stack
# arrived with several that nothing here calls.
#
# gpg          OpenPGP, driven through GPGME
# gpg-agent    holds the secret keys for gpg and gpgsm
# gpgsm        S/MIME
# gpgconf      tells us where the agent listens
# openssl      PKCS#12 plumbing gpgsm cannot do (aarch64 only)
# gpg-protect-tool  only gpgsm's debugging command calls it; kept until the
#                   next stack pass drops it
#
# The locale prune stays: results are read from status lines, and English
# fallback text keeps the few remaining message checks predictable.
GPGDIR=%{buildroot}%{_datadir}/%{name}/gpg
rm -rf "$GPGDIR"/lib/cmake "$GPGDIR"/lib/pkgconfig
find "$GPGDIR/lib" -maxdepth 1 -type l -name '*.so' -delete
KEEP_BIN=" gpg gpg-agent gpgsm gpgconf openssl "
for f in "$GPGDIR"/bin/*; do
    [ -e "$f" ] || continue
    case "$KEEP_BIN" in
        *" $(basename "$f") "*) : ;;
        *) rm -rf "$f" ;;
    esac
done
KEEP_LIBEXEC=" gpg-protect-tool "
for f in "$GPGDIR"/libexec/*; do
    [ -e "$f" ] || continue
    case "$KEEP_LIBEXEC" in
        *" $(basename "$f") "*) : ;;
        *) rm -rf "$f" ;;
    esac
done
rm -rf "$GPGDIR"/share/locale "$GPGDIR"/share/info "$GPGDIR"/share/man \
       "$GPGDIR"/share/doc "$GPGDIR"/share/aclocal "$GPGDIR"/share/common-lisp

# Strip our own binaries so no build-time paths (developer home dir / name)
# remain in the shipped app.
strip %{buildroot}%{_bindir}/%{name} || true
strip %{buildroot}%{_libdir}/qt5/qml/SFMail/Gpg/libsfmailgpg.so || true
%if %{with search}
strip %{buildroot}%{_libdir}/qt5/qml/SFMail/Search/libsfmailsearch.so || true
%else
# The page needs the plugin; without it, it is never offered — and does not ship.
rm -f %{buildroot}%{_datadir}/%{name}/qml/pages/ExtendedSearchPage.qml
%endif

# The QML of the frozen OpenPGP-only helper app lives in the same source tree
# but belongs to a different program. It is dead weight here — and dead code
# that ships still has to be audited, so it does not ship.
rm -f %{buildroot}%{_datadir}/%{name}/qml/pages/Pgp*.qml
rm -f %{buildroot}%{_datadir}/%{name}/qml/harbour-sfmail-pgp.qml

desktop-file-validate %{buildroot}%{_datadir}/applications/%{name}.desktop || echo "warn"

for size in 86x86 108x108 128x128 172x172; do
    if [ -f src/icons/${size}/%{name}.png ]; then
        install -D -m 0644 src/icons/${size}/%{name}.png \
            %{buildroot}%{_datadir}/icons/hicolor/${size}/apps/%{name}.png
    fi
done

# --- Notification hand-off ---------------------------------------------------
# The QMF notification plugin has the target of a "new mail" tap compiled in
# (com.jolla.email.ui → openMessage); the only way to receive it is to own that
# bus name. Owning it at runtime is not enough on a cold start, so the D-Bus
# activation entry has to point here too — and that file belongs to jolla-email,
# which is why it is rewritten in a scriptlet instead of shipped in %%files (an
# RPM file conflict would block installation outright).
#
# The original is kept next to it and put back on uninstall, so removing this
# package hands mail notifications straight back to the stock client.
%define emailsvc %{_datadir}/dbus-1/services/com.jolla.email.ui.service
%define emailsvcbak %{emailsvc}.sfmail-orig

# Back up only a file that is NOT already ours. Without that check a reinstall
# after an uninstall that left our own dispatcher behind would save the
# dispatcher as "the previous owner" — and switching the hand-off off would then
# point the dispatcher at itself.
%post
if [ -f %{emailsvc} ] && [ ! -f %{emailsvcbak} ] \
   && ! grep -q 'mailui-dispatch' %{emailsvc}; then
    cp -a %{emailsvc} %{emailsvcbak}
fi
cat > %{emailsvc} <<'SFMAIL_EOF'
[D-BUS Service]
Interface=/com/jolla/email/ui
Name=com.jolla.email.ui
Exec=%{_datadir}/%{name}/bin/mailui-dispatch
SFMAIL_EOF

# A jolla-email update reinstalls its own copy of the service file and would
# silently take the notifications back. Re-claim it whenever that package is
# touched, so the setting survives OS updates.
%triggerin -- jolla-email
# jolla-email just wrote its own file back; that is the one worth keeping, so
# refresh the backup — but never save our dispatcher as the previous owner.
if [ -f %{emailsvc} ] && ! grep -q 'mailui-dispatch' %{emailsvc}; then
    cp -a %{emailsvc} %{emailsvcbak}
fi
cat > %{emailsvc} <<'SFMAIL_EOF'
[D-BUS Service]
Interface=/com/jolla/email/ui
Name=com.jolla.email.ui
Exec=%{_datadir}/%{name}/bin/mailui-dispatch
SFMAIL_EOF

%postun
# $1 == 0 is a real uninstall; on an upgrade the old package's %%postun runs
# AFTER the new one's %%post, so restoring there would undo the fresh claim.
if [ "$1" -eq 0 ]; then
    if [ -f %{emailsvcbak} ]; then
        mv -f %{emailsvcbak} %{emailsvc}
    elif grep -q 'mailui-dispatch' %{emailsvc} 2>/dev/null; then
        # Nothing to hand back to, and the file points at a program that is
        # being removed: leaving it would make every mail activation fail.
        rm -f %{emailsvc}
    fi
fi

%files
%defattr(-,root,root,-)
%license LICENSE THIRD-PARTY-NOTICES.md
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_libdir}/qt5/qml/SFMail/Gpg
%if %{with search}
%{_libdir}/qt5/qml/SFMail/Search
%endif
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
%{_sysconfdir}/sailjail/permissions/EmailUi.permission

%changelog
* Fri Jan 01 2027 harbour-sfmail contributors 0.8.26-1
- This release fixes two faults that could harm you. Please update.
- Forwarding could send the wrong message. Between 0.8.22 and 0.8.25 the
  decrypted original of a forward lay in a shared place. If another encrypted
  message was decrypted before the forward was sent, that other message went
  out instead. The answer to an encrypted invitation could go to the wrong
  organizer in the same way. Every message now has a place of its own, which is
  removed when the message is closed.
- The bundled GPGME could free memory twice while reading what GnuPG reports
  (CVE-2026-129975), in every version since 0.5.0. The upstream fix is in.
- In a clearsigned message, details of a key block placed next to the signed
  text could appear as if they had been signed (upstream T6622). Fixed.
- Nothing is sent any more when an attachment or a forwarded original cannot be
  read; until now it was left out and only the log said so. A line break in a
  subject or name can no longer add header lines of its own.
- The dialog for importing a key or certificate now imports exactly what it
  shows. A search result arriving late could take its place, and a certificate
  file could bring along more certificates than were listed.
- HTML mail is filtered by what is allowed instead of by what is forbidden, as
  some malformed tags got past the old filter. In addition the user interface has
  no network access at all.
- Forwarding warns when a subject that was encrypted would go out readable, and
  saving a draft or template warns when its text comes from an encrypted message.
- S/MIME: mail that is only signed and travels as one piece shows its text and
  attachments. Forwarding an encrypted message carries the unchanged original;
  since 0.8.22 it carried only text and attachments. Text is no longer cut off
  at a line starting with two dashes.
- Text in older character sets is shown correctly in decrypted mail. Attachments
  that the sender hung onto the HTML version are listed, and HTML text that
  continues after an attachment is complete. Messages
  with an empty part no longer count as incomplete.
- Search: asking the server no longer empties the list of local hits. In the
  extended search a text can be looked for on the server, and together with other
  conditions "all" means all; since 0.8.24 it returned messages without the text.
- Signing with inline PGP while attachments are present no longer leaves the
  message in a state in which it looked sent but was not.
- Answers to invitations carry a valid time stamp in every language. For a single
  date of a repeating event the dialog says that the answer names that date.
- The bundled GnuPG is 2.5.25, with libgcrypt 1.12.5, libksba 1.9.3 and
  libgpg-error 1.62. S/MIME mail is encrypted with AES-256 in CBC mode, which
  older clients can open as well.

* Thu Dec 31 2026 harbour-sfmail contributors 0.8.25-1
- Calendar invitations are shown and can be answered. Until now a calendar
  part that was not marked as an attachment did not appear at all, and a
  message that consists of nothing but the invitation looked empty. The event
  now stands above the text with title, time (in the time of this device),
  place and organizer.
- "Accept", "Tentative" and "Decline" send the organizer an answer their
  calendar can read. Before it goes out, a dialog shows the address it goes to
  and the address it is sent as; the invited one is preselected, aliases
  included. "Suggest another time" opens an ordinary mail with the details of
  the event, which works with every calendar.
- "Open in calendar" hands the event to the calendar app, where the import is
  confirmed. Accepting offers to do that next, because an answer alone enters
  nothing there. A cancellation is shown as such; removing the event from the
  calendar is up to you.
- An answer is never encrypted, because the organizer's calendar could not
  read it. If the invitation came encrypted, the answer leaves out title,
  place and time, and the dialog says what remains visible.
- Not recognised yet: an invitation inside an S/MIME message that is signed
  but not encrypted and packed into a single smime.p7m.

* Tue Oct 27 2026 harbour-sfmail contributors 0.8.24-1
- Extended search. On the search page, the pull-down menu now offers
  "Extended search": conditions on sender, recipient, subject and message
  text, joined with "all" or "any", each one can be negated; narrowed by
  accounts (several at once, or all), a date range and attachments. The
  device is searched on request, the server only when asked, one account at a
  time. The server is only asked what it understands - sender, recipient,
  subject and text - and every hit it returns is checked against the full
  filter on the device, so a date range or attachment filter is never lost on
  the way. Without a condition the server is not asked at all. Attachments
  are only known for messages whose structure has been downloaded. As with the
  plain search, the text of encrypted messages is not searched and nothing is
  decrypted.
- The extended search is a plugin of its own. A build without it
  ("--without search") offers only the plain search and otherwise works
  unchanged; the search page offers the extended search only when the plugin
  can be loaded.

* Thu Oct 01 2026 harbour-sfmail contributors 0.8.23-1
- Mail can be searched. "Search" in the pull-down menu of a mailbox looks
  through the whole account, every folder, by sender, subject and message
  text; each hit says which folder it is in. What is stored on the device is
  searched as you type. The server is asked only when you tap "Search on the
  server": its matches are added to the list, and the page says when it is
  done, when there is no connection, and how many further matches were left on
  the server. Searching never syncs a folder, so it cannot remove anything
  stored. The text of encrypted messages cannot be searched; they are found by
  sender, and by subject where the subject travels in the clear - a subject
  hidden by protected headers is only "..." to a search. Not every account
  type can search on the server.

* Thu Oct 01 2026 harbour-sfmail contributors 0.8.22-1
- Messages can be forwarded. "Forward" sits above "Reply" in the pull-down
  menu. The original goes out unchanged, as a part of its own after the note
  you write: its HTML, its embedded pictures and its attachments stay as they
  were. Nothing of it is filtered or rewritten. For an encrypted message that
  is the decrypted content - forwarding it needs decrypting first - and it is
  encrypted anew for the new recipients. Sending it unencrypted takes a second
  tap on Send after a warning. If parts of a message are still on the server,
  they are fetched first; if they cannot be fetched, the message is not
  forwarded rather than forwarded incomplete.
- Decrypted messages offer the simple HTML view too. Until now the HTML part
  was dropped while decrypting, so a message that arrived encrypted could only
  be read as plain text.

* Mon Sep 28 2026 harbour-sfmail contributors 0.8.21-1
- Message text can be selected and copied. Press and hold the text: the word
  under the finger is selected, the handles widen the selection, and whatever
  is selected goes to the clipboard. In the simple HTML view the text turns into
  its plain form for this, with each link's address written after it, so links
  can be copied too. "Done", a tap beside the text or leaving the message ends
  it. Links in the HTML view still open with a tap.
- Decrypting no longer insists on a passphrase. A secret key does not have to
  have one, and the dialog could not be confirmed empty, so such a key could not
  read anything. Decryption is now tried without a passphrase first, and the
  dialog only appears when the key asks for one. Signing with a PGP key and
  backing up or extending one accept an empty passphrase as well. Exporting an
  S/MIME certificate still needs one: there it protects the exported file.

* Mon Sep 28 2026 harbour-sfmail contributors 0.8.20-1
- The app no longer disappears after a few switches to the background and back.
  On devices with a newer graphics layer it ended silently - no message, no
  trace in its log - usually on the second to fourth return from the app
  switcher, with or without a decrypted message on screen. The program carried
  a single byte of thread-local storage, and that byte sat in the area the
  platform's graphics layer keeps for itself; a render thread started on the
  stack of a finished one then found a stale pointer there. The program now
  carries no thread-local storage at all.

* Fri Sep 25 2026 harbour-sfmail contributors 0.8.19-1
- Mail can be sent again. Releases 0.8.14 to 0.8.18 could not send at all: the
  composer looked up the accounts through a property the account list does not
  have, so the sender stayed empty and every attempt - sending, replying, saving
  a draft or a template, and every mailto: link handed to the app - ended at
  "Choose an account". The alias addresses announced in 0.8.14 were therefore
  never offered either. The sender list is read correctly now.
- All outgoing mail goes through one queue. With mail waiting in two accounts
  the second transmission was refused outright and never tried again; accounts
  are now sent one after the other, S/MIME mail included, each with its own
  retry schedule. A transmission that shows no sign of life for five minutes is
  given up and retried; one that is still moving is not cut off. When a message
  has to go out as several copies, one per blind recipient, it goes out as all
  of them or none: if one copy cannot be queued, the others are taken back.
- A refused sign-in is no longer retried behind your back. Every automatic
  attempt flagged the account in the system as needing attention again. The
  account page now says what happened, and tapping it tries once more after you
  have checked the account. A send that ran out of automatic attempts says so,
  instead of blaming the server.
- Two false alarms after a successful send are gone: messages reported as
  removed from the server, and "not sent" for mail that had been delivered.
- The key agents end with the app. They used to be able to outlive it and keep
  its sandbox alive, after which the icon no longer started the app until they
  were killed. The app now starts them itself, and the system ends them together
  with it however it ends. A shutdown that hangs is completed after three
  seconds, and decrypted copies are removed first. If the app does not start
  from its icon right after this update, restart the device once.
- S/MIME signatures are judged one by one. The verdict for a message carrying
  several signatures could combine the signer of one with the trust of another,
  and so show a valid signature under the wrong name. Each signature is now
  judged on its own, the weakest decides, and a message signed by several
  different certificates is never shown as validly signed. The signer's
  certificate is compared with the sender's address, as for OpenPGP; a key or
  certificate without any address no longer counts as a match.
- Checking an S/MIME signature no longer risks the store. Certificates that a
  verification adds as a side effect are removed afterwards; if the store could
  not be listed beforehand, that clean-up could also remove your own identity
  and your trust anchors. It now removes nothing unless both listings succeed,
  and never a certificate with a private key.
- S/MIME signatures sent as a separate part - the form most other clients use -
  cannot be checked on the device: the system's mail store keeps such messages
  taken apart and rewritten, so the signed bytes are gone. The app now says
  exactly that. A message that is only encrypted no longer carries a line
  claiming its signature could not be checked.
- Signed-only OpenPGP mail no longer shows the system's verdict as if it were
  the app's own. That verdict came from the platform's older GnuPG and keyring;
  the app now states that the message is signed and does not judge it. Messages
  it decrypts and inline-signed text are judged as before.
- Importing a sender's key from an attachment works; the tap did nothing. A key
  block that carries a private key anywhere in it is refused.
- Certificates: an expired, revoked or invalid certificate is no longer offered
  as a recipient, and a stored certificate that shares the address is named in
  the import dialog even when it is marked as an authority. Missing issuer
  certificates are actually fetched when asked for; only a certificate authority
  named exactly as the issuer is taken from the answer.
- The sender check takes the connecting address from the part of the header
  the receiving server wrote, not from the name the sender introduced itself
  with, which could be set to pass the check.
- Passphrases for the S/MIME helper travel through a pipe instead of the process
  environment. An S/MIME signing failure reports its cause. Backups of keys and
  certificates are written completely or not at all.
- The debug-log switch also governs what the app writes to the system journal.
  With it off, only crash and forced-exit markers and the mail-service failures
  shown under "When mail stops arriving" are kept.
- Sharing to e-mail works while the app holds the notification hand-off: files
  and text shared from other apps open in the composer. Files from the app's own
  data are never attached on another program's request.
- Saving a draft that has attachments says first that a draft does not keep
  them.
- Restarting the mail service from "When mail stops arriving" waits a moment in
  which it can be called off, and no longer freezes the page.
- The About page names the licence and where the source is, and the package
  carries the licence texts.

* Fri Sep 18 2026 harbour-sfmail contributors 0.8.18-1
- A stop-gap, and meant to be one. Collecting mail on this platform is the work
  of a system service that every mail application shares. That service miscounts
  the connections it reserves for announced mail: one that drops does not
  reliably give its reservation back, so after a few days of uptime the count has
  crept past its built-in ceiling and the service then refuses to open any such
  connection at all - for every account at once. An account that waits to be told
  about new mail, rather than fetching on a timer, receives nothing until the
  service is restarted. The fault is not in this app and cannot be fixed from
  inside one. It has already been corrected at the source (bug JB#64979), and
  everything added in this release is written to be taken out again as soon as a
  system update carries a working fix to devices.
- Until then, About -> "When mail stops arriving" says what happened and where it
  comes from, shows how many mailboxes this device watches against the limit it
  is measured against, keeps the failures the mail service reported back to the
  app (kept even while debug logging is off, because such a fault is noticed long
  afterwards), and offers a button that restarts that service.

* Tue Sep 15 2026 harbour-sfmail contributors 0.8.17-1
- An encrypted message no longer shows the armour of its ciphertext where the
  list shows a preview. It says that it is encrypted instead.
- The About page shows the app's own icon rather than the system's placeholder
  tile.
- The example commands for generating a key and a certificate use a neutral
  example name.

* Tue Sep 15 2026 harbour-sfmail contributors 0.8.16-1
- Opening a folder no longer deletes what is kept in it. Asking the server for a
  folder's message list hands it the last word over the local copies: a folder
  the server reports as empty is emptied on the device too, at once, with no way
  back. That request went out by itself every time a folder was opened. It is now
  made only for a folder that holds nothing here, and otherwise by hand through
  "Sync" — which first says how many messages are at stake when the server has
  never announced any for that folder.
- Messages that disappear are said out loud. When the store drops messages
  because the server no longer has them, the list says so, instead of leaving it
  to be noticed as a gap.
- A message that is already on the device is no longer fetched again when it is
  opened. The check that was meant to establish this never once said yes: it
  asked a mark that the store sets as soon as a message has any content at all
  and never clears, so every open asked the server for the message once more —
  and asking for a message the server no longer keeps is what makes the local
  copy disappear. Completeness is now read from the message itself, part by part.

* Sun Sep 13 2026 harbour-sfmail contributors 0.8.15-1
- Deleting a message acts on the message that was chosen. A context menu can
  stand open for as long as the reader likes, and in that time the list can be
  re-sorted underneath it — mail arriving, a sync, the message just read being
  written back — so the delete could land on a different row. The message is now
  pinned the moment the menu opens, and so are the other entries of that menu.
- A delete that is counting down belongs to the page it was started on. Opening
  another message, going back, or putting the app aside takes it back, instead
  of leaving a countdown running out of sight that would carry the delete out
  the moment you came back.
- A second delete during a running countdown no longer inherits what is left of
  the first one's four seconds. The two are still carried out together, as the
  bar says, but the countdown starts over so every message gets the same time to
  be taken back.

* Mon Sep 08 2026 harbour-sfmail contributors 0.8.14-1
- HTML mail is readable again. A message that brings its own colours used to
  keep them, so text written for white paper arrived as dark grey on a dark
  screen, and where the light text sat on a background image that the app does
  not load, nothing was left to read. Colours from the message are now dropped
  and the theme's own are used.
- Messages whose HTML part had not been fetched yet were shown as the stub text
  their sender puts there for clients that cannot read HTML. The HTML part is
  now requested and displayed when it arrives.
- The address book works: contacts are listed in the order the system sorts
  them, one line per address, and the search field filters as you type — it had
  no effect at all before. Recipient fields suggest addresses after two
  characters, from your remembered addresses, from the keys and certificates you
  hold, and from the address book.
- Alias addresses can be used as the sender. The addresses configured for an
  account in the system settings are offered in the composer, and the one chosen
  is what the message — including its protected headers — is sent from.
- Addresses can be remembered by pressing and holding the sender block, and
  managed on a page of their own. The list says where else an address is already
  known — address book, PGP key, S/MIME certificate — before a second copy of it
  is made, and an address already remembered is named as such instead of being
  offered again. The address book no longer lists the same address twice when
  two sources hold it.
* Sun Sep 07 2026 harbour-sfmail contributors 0.8.13-1
- An attachment opens on the first tap. The note of what you asked for used to
  live in the attachment list itself; finishing the download rebuilds that list,
  which threw the request away, so the first tap did nothing and only a second
  one — on an attachment that was already downloaded — opened anything. A failed
  download now says so instead of leaving a notice standing.
- Attachments no longer collect in the picture gallery. Fetching a part makes
  the mail framework drop a copy in the download folder, which the media indexer
  walks, so every image you merely looked at was listed there afterwards — and
  for encrypted mail that copy was the decrypted one. Attachments are now opened
  from a directory the indexer skips, and the framework's copy is removed once it
  has served its purpose. Keeping an attachment is what "Save as…" is for.
- A message no longer looks empty until you ask for it by hand. The store marks
  every incoming message as both complete and partial, so the reader believed a
  289 kB mail was fully present and displayed its five-character preview as the
  whole text. It now asks the question that actually distinguishes the two.
- The About page explains the tile of the other mail client that flashes up when
  you tap a notification: nothing is starting there, this app is unaffected, and
  it says how to take that entry out of the way if it bothers you.
* Sun Sep 06 2026 harbour-sfmail contributors 0.8.7-1
- S/MIME signatures are now actually verified. Until this release the app
  reported "Signed S/MIME message" on the strength of a header alone and listed
  the certificates the message carried; nothing was checked. Signatures are now
  put to gpgsm and the reader states the outcome: valid, valid but issued by an
  authority you have not trusted, invalid, or not checkable. The certificates a
  message brings along are no longer left behind in the store as a side effect.
- Importing somebody's certificate goes through a dialog first: subject,
  addresses, issuer, fingerprint, expiry, and a warning when a different
  certificate is already stored for that address. A root becomes a trust anchor
  only if you say so; it used to happen by itself. Missing issuer certificates
  are fetched only on request, only over HTTPS, and never become trusted.
- The OpenPGP signature verdict distinguishes what it used to hide: a revoked or
  expired key no longer reads as an ordinary signature, and a good signature made
  by a key that does not carry the sender's address is flagged as such. A key
  block containing several keys names all of them before importing.
- Recipient lookup matches the address exactly. A key for
  "you@example.com.somewhere-else" can no longer answer a search for
  "you@example.com".
- Message lists and headers are drawn as plain text. A crafted subject line
  could previously make the list fetch a remote image, which tells the sender
  that the message was displayed.
- Decrypted attachments are erased when the app starts and when it closes,
  including the copies handed to other apps. The debug log is off by default,
  capped in size, and readable only by its owner.
- Mail that could not be sent is visible: the account page shows how much is
  waiting and retries every account, not just the last one used. Delivery
  failures are told apart by their cause instead of by pattern-matching the
  server's reply.
- The bundled GnuPG stack ships only the programs the app runs, its sources are
  checked against recorded digests at build time, and the unused pinentry stub
  is gone. The aarch64 package states its real requirement: Sailfish OS 5.1.
- The interface speaks 32 languages.

* Tue Aug 18 2026 harbour-sfmail contributors 0.8.4-1
- Release build from the repository tree, so the package header names the
  project's repository (the 0.8.3 packages carried an incomplete URL). Also
  the first version offered on OpenRepos. No change to the app itself.

* Sat Aug 15 2026 harbour-sfmail contributors 0.8.3-1
- Key selection tightened, prompted by an external review. The recipient key
  dialog shows each key's full fingerprint (the identity an out-of-band check
  compares), no longer pre-selects a key when the choice is ambiguous, and
  revoked/expired/signing-only keys cannot be chosen at all. Recipient checks
  count only keys that can actually encrypt, so a signing-only key fails at
  selection time instead of inside the encrypt job. Encrypt-to-self prefers
  the account's own secret key, so the Sent copy is always readable. An
  unused engine entry point that auto-imported keyserver results was removed;
  the one remaining lookup path never imports without confirmation. The
  README documents the trust model.

* Sat Aug 15 2026 harbour-sfmail contributors 0.8.2-1
- Passphrase hardening in the app process itself. The process is no longer
  ptrace-able or dumpable by other processes of the same user (it holds
  passphrases and, briefly, decrypted key material); a crash therefore leaves
  no core dump - the in-app log keeps its crash marker. All passphrase fields
  are marked as sensitive input so the keyboard never learns them, and they
  clear themselves when the dialog leaves the screen or the app loses the
  foreground. In-memory passphrase copies are wiped once handed over.

* Fri Aug 14 2026 harbour-sfmail contributors 0.8.1-1
- S/MIME hardening, prompted by an external review. Signing exported the private
  key into a temporary unencrypted PEM file and passed passphrases to openssl as
  "-passin pass:..." on the command line - and a process command line is readable
  by every other process on the system. Passphrases now travel through the child
  process environment only, and private key material no longer touches the disk
  at all: it is piped between gpgsm and openssl in memory, in every path
  (signing, .p12 import, certificate generation), and wiped after use. What
  remains on disk is public certificates and the passphrase-protected .p12.

* Fri Aug 14 2026 harbour-sfmail contributors 0.8.0-1
- The bundled GnuPG stack moves from the end-of-life 2.2 line (2.2.43, no fixes
  since the end of 2024) to the maintained stable line: GnuPG 2.5.21 with
  current libgcrypt, libksba, libgpg-error, npth and libassuan. This closes
  CVE-2025-68973, an out-of-bounds write in the armor parser - the code path
  every incoming encrypted or signed message walks through. Keyrings are
  untouched; existing keys keep working.
- Backing up a secret key to Documents works again. It had been broken since the
  0.5.0 engine port (the export called an API that refuses secret material) and
  the error was misreported as a wrong passphrase.
- The notification hand-off is now a switch (About -> System), default on.
  Switching it off hands "new mail" taps, mailto: links and "share via email"
  back to the client that owned them before this package was installed.
- Completed the German translation (43 missing strings) and silenced a bogus
  gpgsm version complaint in the journal.

* Fri Aug 14 2026 harbour-sfmail contributors 0.7.1-1
- Fixed the crash that could take the app down after reading a message. Deleting
  several messages right after opening one killed the app at the end of the
  countdown, and the messages were still there afterwards - it never got as far
  as deleting them. The cause was ours: EmailAgent looks like an ordinary QML
  element, but the mail plugin keeps a single internal pointer to it that every
  constructor overwrites and no destructor clears. The app created one per page,
  so closing a page left that pointer aimed at freed memory, and the next
  operation that used it walked a dead queue. There is now exactly one agent for
  the whole app, created once and never destroyed. The same fault is the likely
  cause of the occasional crashes after sending or when marking all as read.
- Opening a message no longer asks the server for something it already has. The
  body getters fetch on their own when the plain-text part is not fully local,
  which for encrypted mail is always - the readable text sits inside the
  encrypted part. Every binding that read the body produced one pointless
  request, which then queued up behind sending. The body is read once now, and
  not at all for encrypted mail.

* Fri Aug 14 2026 harbour-sfmail contributors 0.6.9-1
- Blind copies stay blind. One encrypted message names every recipient key in the
  clear (one packet per key in OpenPGP, one RecipientInfo per certificate in
  S/MIME), so anyone receiving it could read the whole list - a blind copy was
  blind in the headers only. Encrypted mail is now sent as one message per
  audience: the open recipients get theirs, every blind copy gets its own,
  encrypted only to the keys that belong in it.
- Blind copies were not encrypted to at all before this. The composer resolved
  keys for To and Cc only, so a blind recipient received a message encrypted to
  everyone but them and could not open it. S/MIME was never affected.
- The subject is no longer sent in the clear. Encrypted mail carries the real
  subject inside the encrypted part as a protected header and shows "..."
  outside, as other clients do. Clients without support for protected headers
  show "..." and reply with "Re: ...", and server-side search sees only the
  placeholder.
- The recipients travel inside the encryption as well, so a blind copy can still
  see whom the message was addressed to. The reader prefers those values over the
  visible headers - showing the outer To of a blind copy would claim its own
  recipient had been addressed.
- The encryption info now says which recipient key is listed in To/Cc, which is
  the sender's own, and which stands in no header at all.
- Inline PGP refuses a blind copy instead of pretending it can hide one: one
  armoured block in one message cannot serve separate audiences.

* Thu Aug 13 2026 harbour-sfmail contributors 0.6.1-1
- Encrypted mail is sent as encrypted mail again. QMF re-derives a MIME part's
  Content-Type from the file extension while parsing, and ".asc" is ambiguous in
  the shared MIME database - text/plain outranks the PGP types. The ciphertext
  part therefore left the device declared as text, which content filters score as
  an obfuscated payload; one provider answered 554. The part no longer carries a
  filename, so nothing can be re-guessed and application/octet-stream stands.
- Messages stuck in the outbox can be sent again, by hand from the outbox menu and
  automatically after 1, 2, 5, 10, 15, 30, 45 and 60 minutes. A permanent refusal
  (SMTP 5xx) schedules no retry - it would not help and only burdens the server.
- S/MIME picks its own certificate instead of handing gpgsm an address. With
  several certificates on one address gpgsm refused to choose at all; now the app
  chooses - an explicit preference first, otherwise the newest valid one that can
  encrypt - and passes the fingerprint. The preference is set per address in the
  certificate page.
- MIME boundaries are random instead of derived from message size and recipient
  count, and the User-Agent header is gone.

* Thu Aug 13 2026 harbour-sfmail contributors 0.5.5-1
- S/MIME works again on aarch64. Rebuilding the GnuPG stack in 0.5.4 replaced the
  staged tree wholesale and dropped three files it does not build itself: the
  bundled openssl, its legacy provider and pinentry. gpgsm was still present, but
  S/MIME also needs a runnable openssl, so it reported itself unavailable. The
  three now live in stack/extras/ as versioned inputs, build-stack.sh installs
  them, and a manifest check fails the build if any required file is missing.
  PGP was never affected, and armv7hl carries no openssl by design.

* Thu Aug 13 2026 harbour-sfmail contributors 0.5.4-1
- The bundled GnuPG stack was rebuilt so it no longer carries build paths. Its
  binaries had an absolute staging directory in RUNPATH and compile paths in
  their debug info, which 0.5.0 and 0.5.1 shipped. build-stack.sh now stops
  libtool from hardcoding the staging path, strips libexec/ as well as bin/ and
  the libraries, drops the bundled info/man/doc, and refuses to continue if a
  build path survives into a staged file.

* Thu Aug 13 2026 harbour-sfmail contributors 0.5.3-1
- Minimising the app now aborts a running delete countdown outright. 0.5.2 only
  suppressed the delete if the countdown expired while the app was away, so
  going out and coming back inside the four seconds still deleted.

* Thu Aug 13 2026 harbour-sfmail contributors 0.5.2-1
- Cancelling a delete now cancels it. The countdown lived inside the message
  row, and Silica runs such a timer when its row is destroyed - deleting one
  message rebuilt the list and fired the neighbour's still-running countdown,
  including one the user had tapped to cancel. Deleting runs off a page-level
  timer now, and leaving the page aborts instead of deleting.
- Messages can be moved between folders, in every folder rather than only in
  Trash: from a message's context menu, from the reader, and for a whole
  selection at once. Until now a message could be deleted but not put back.
