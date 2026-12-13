# ADR-010: ZIP reading for screensaver package import (vendored QuaZip 1.4)

- Status: Accepted (screensaver feature)
- Date: 2026-12-10
- Supersedes: none
- Scope: screensaver package importer (`kaeru_screensaver`)

## Context

Declarative screensaver packages are ZIP archives that must be validated and
extracted without executing any package-supplied code. Qt 6.2 has no public
ZIP reader (`QtCore` exposes only private headers, which this project does
not use). The importer needs entry metadata (names, sizes, Unix external
attributes for symlink detection) and streaming decompression with hard
caps, on both Linux (Qt 6.2 floor) and Windows (Qt 6.8.3/MinGW).

Constraints: no Qt private headers; no hand-rolled ZIP parser (a fragile
ad-hoc parser is exactly how traversal/bomb bugs happen); licence must be
compatible with Kaeru's GPL-3.0-or-later distribution and with static
linking into `kaeru.exe`/`kaeru`; the dependency must build unattended in
both the Debian package build and the Windows MinGW build.

## Decision

Vendor **QuaZip 1.4** (upstream <https://github.com/stachenov/quazip>,
tag `v1.4`) under `third_party/quazip/`, built as a small static library
(`kaeru_quazip`) linked against zlib (`find_package(ZLIB)`):

- Only the core reader sources are vendored (`quazip`, `quazipfile`,
  `quazipfileinfo`, `quazipnewinfo`, `quaziodevice`, `qioapi`, checksums,
  MiniZip `zip.c`/`unzip.c`). `JlCompress` (its convenience extraction
  helper) is deliberately **excluded**: extraction is performed by the
  importer's own validating code so that no archive entry is ever written
  without passing the §8 security checks first.
- `QUAZIP_STATIC` is defined for the vendored build.
- The vendor copy is pinned; upgrades are deliberate, reviewed
  replacements of `third_party/quazip/` plus the `COPYING` file. The only
  intentional deviation from upstream 1.4 is a small compatibility shim
  in `quazip_qt_compat.h`: when the optional `QtCore5Compat` module is
  absent, a minimal UTF-8 `QTextCodec` replacement is used (QuaZip only
  converts entry names/comments, and Kaeru packages are ASCII/UTF-8).

Licence: QuaZip is LGPL-2.1 **plus a static linking exception** (see
vendored `COPYING`), which permits static linking into the GPLv3 Kaeru
executables provided each module's own licence terms are met. The bundled
MiniZip parts are under the zlib licence. Both are recorded in
`THIRD_PARTY_NOTICES.md`. zlib itself is a system library on Linux
(`zlib1g-dev` added to Debian `Build-Depends`) and part of the MinGW
toolchain on Windows; nothing extra is redistributed.

## Consequences

- Linux package build gains a standard build dependency (`zlib1g-dev`);
  no new runtime dependency (zlib is already pulled in via Qt).
- Windows portable/installer builds are unchanged: QuaZip and zlib are
  compiled into `kaeru.exe`; `windeployqt` output is unaffected.
- QuaZip 1.4 targets the Qt 6.2 era, keeping the Linux floor intact. The
  importer uses only long-standing QtGui/QtCore APIs elsewhere.
- If a future QuaZip upgrade jumps its Qt floor, the vendored pin makes
  that a conscious decision rather than a build break.

## Alternatives considered

- **Qt private headers (`qzipreader_p.h`):** rejected — private API, not
  available to the Linux 6.2 build in a supported form.
- **Hand-written ZIP reader on zlib inflate:** rejected — exactly the
  fragile ad-hoc parser this ADR exists to avoid; central-directory and
  extra-field edge cases are where traversal/bomb bugs hide.
- **System `libzip`/`libquazip` package:** rejected — adds a runtime
  dependency to the `.deb` and a deployment problem to the Windows
  portable ZIP for no benefit over vendoring the pinned sources.
- **External `unzip`/`tar` process:** rejected — platform availability
  varies, and shelling out to parse attacker-controlled archives widens
  the attack surface.
- **QuaZip 1.7.x:** viable today, but 1.4 is the last line certain to
  predate any post-6.2 API use; pinning 1.4 keeps the Qt 6.2 floor
  honest. Upgrade later deliberately if needed.
