# Third-party notices

`harbour-sfmail` is licensed GPL-3.0-or-later. It builds on and/or bundles the
third-party components below.

## Bundled (redistributed in the RPM)

The app ships a self-contained, maintained GnuPG 2.5 stack under
`/usr/share/harbour-sfmail/gpg/`, compiled for the target from the upstream
releases below. The source tarballs are included in this repository under
[`stack/src/`](stack/src/) (this is the "corresponding source" required by the
GPL/LGPL), and their SHA-256 digests are recorded in
[`stack/build-stack.sh`](stack/build-stack.sh), which refuses to build anything
that does not match.

The sources are **not** built untouched. The script itself applies two Qt 5.6
compatibility fixes to the Qt binding (Sailfish OS ships Qt 5.6, the binding uses
two newer calls) and a backport of the `deleteKey` flags added in a later GPGME.
Four more changes are kept in [`stack/patches/`](stack/patches/):

- GPGME: the upstream fix for a double free while reading status lines
  (CVE-2026-129975), taken from 1.24.4
- GPGME: the upstream fix that keeps anything but the signed text out of the text
  of a clearsigned message (T6622), taken from 1.22.0
- GnuPG: the upstream fix that reports the successful decryption of GCM-encrypted
  S/MIME mail
- GnuPG: exported PKCS#12 files are written in a form other programs accept

GPGME stays at 1.18.0 because later Qt bindings need a newer Qt than the target
systems have.

| Component | Version | License | Upstream |
|-----------|---------|---------|----------|
| GnuPG (gpg, gpg-agent, gpgsm, gpgconf, gpg-protect-tool) | 2.5.25 | GPL-3.0-or-later | https://gnupg.org/ |
| Libgcrypt | 1.12.5 | LGPL-2.1-or-later | https://gnupg.org/software/libgcrypt/ |
| libgpg-error | 1.62 | LGPL-2.1-or-later / GPL-2.0-or-later | https://gnupg.org/software/libgpg-error/ |
| libassuan (two runtimes side by side) | 3.0.2 + 2.5.7 | LGPL-2.1-or-later | https://gnupg.org/software/libassuan/ |
| libksba | 1.9.3 | GPL-3.0-or-later / LGPL-3.0-or-later | https://gnupg.org/software/libksba/ |
| nPth | 1.8 | LGPL-2.1-or-later | https://gnupg.org/software/npth/ |
| GPGME (+ GpgME++) | 1.18.0 | LGPL-2.1-or-later (lib) | https://gnupg.org/software/gpgme/ |
| QGpgME (Qt binding, from the GPGME tarball) | 1.18.0 | GPL-2.0-or-later | https://gnupg.org/software/gpgme/ |
| OpenSSL (`bin/openssl`, legacy provider; aarch64 only) | 3.5.6 | Apache-2.0 | https://openssl.org/ |

The OpenSSL binary and its legacy provider are the ones the operating system
itself ships (package `openssl-3.5.6`), copied into the app's own directory
because the sandbox hides other applications' files. This is why the aarch64
package requires Sailfish OS 5.1 or newer.

No `pinentry` is shipped. `gpg-agent` receives every passphrase through the
loopback mechanism, so it never asks one, and a program that is never called has
no business in a package that handles keys.

Both libassuan runtimes are intentional: `.so.9` serves GnuPG 2.5 (API 3),
`.so.0` serves GPGME 1.18 (API 2).

dirmngr and scdaemon are deliberately not built (no TLS backend / no card
support); keyserver lookups use the app's own HTTPS code instead.

The bundled GnuPG also ships its own standard data file
`share/gnupg/distsigkey.gpg` (the GnuPG release-signing public keys) — GnuPG's
own public file, part of every GnuPG installation.

Full license texts ship inside each upstream tarball (`COPYING`,
`COPYING.LGPL21`, `COPYING.LGPL3`, …) under `stack/src/`.

## Runtime dependencies (NOT bundled — provided by the OS)

These are used through their public APIs; no source from them is copied into
this project.

| Component | License | Notes |
|-----------|---------|-------|
| Qt 5 | LGPL-3.0 / GPL | Qt framework |
| Sailfish Silica | proprietary (Jolla) | SDK UI toolkit, present on device |
| QMF / libqmfclient (Qt Messaging Framework) | LGPL-2.1 | mail store / send, dynamically linked |
| nemo-qml-plugin-email (`Nemo.Email`) | BSD-3-Clause | accounts, folders, messages QML API |

> The stock Sailfish mail app uses the same `Nemo.Email` / QMF building blocks.
> harbour-sfmail's UI and PGP integration are original; no code from the stock
> mail app was copied.
