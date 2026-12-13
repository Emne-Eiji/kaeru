# Third-party notices

Kaeru itself is licensed under the GNU General Public License, version 3 or
later (see `LICENSE`). The Windows build is distributed with the following
third-party components.

## Qt 6

The Windows executables link dynamically against Qt 6 (Core, Gui, Widgets,
Network, Sql) and ship the unmodified Qt runtime DLLs and plugins produced by
the Qt project.

- Project: <https://www.qt.io/>
- Source: <https://download.qt.io/official_releases/qt/>
- License: GNU Lesser General Public License v3, or GNU General Public
  License v2/v3, or a commercial Qt license. Kaeru uses Qt under the
  LGPLv3/GPLv3 options.
- Qt is used as a shared library; the DLLs in this distribution may be
  replaced with compatible builds. No Qt source is modified.

## MinGW-w64 runtime

The Windows build is produced with MinGW-w64 GCC 13.1 and redistributes
`libgcc_s_seh-1.dll`, `libstdc++-6.dll`, and `libwinpthread-1.dll`.

- Project: <https://www.mingw-w64.org/>
- License: GCC Runtime Library Exception and the MinGW-w64 runtime license
  (permissive; see the upstream project for the exact texts).

## Inno Setup (installer only)

The setup executable is generated with Inno Setup 6. Inno Setup itself is not
included in the installed application.

- Project: <https://jrsoftware.org/isinfo.php>
- License: Inno Setup License (free to use, including commercial use).

## Frog artwork

The Kaeru frog illustrations in `resources/icons/frog/` are part of the Kaeru
project and are distributed under the same GPL-3.0-or-later terms as the
application, unless a file states otherwise.

## QuaZip 1.4 (vendored, screensaver package import)

Kaeru vendors QuaZip 1.4 sources under `third_party/quazip/`, statically
linked into the application to read screensaver package archives
(ADR-010). The vendored copy carries one documented compatibility shim
(minimal UTF-8 `QTextCodec` fallback in `quazip_qt_compat.h` when the
optional QtCore5Compat module is absent); see ADR-010.

- Project: <https://github.com/stachenov/quazip> (tag `v1.4`)
- License: GNU Lesser General Public License v2.1 plus a static linking
  exception (vendored `third_party/quazip/COPYING`); the bundled MiniZip
  portions are under the zlib license.
- zlib (system library / MinGW toolchain component) is used for
  decompression and is not redistributed by Kaeru.

## Neon Horizon placeholder artwork

The Neon Horizon screensaver currently renders with simple placeholder
artwork generated in code (`src/screensaver/NeonPlaceholders.cpp`). These
placeholders are original Kaeru code with no external assets. Final
redistribution artwork must be independently created and recorded here
with its provenance and licence before inclusion in a release; no
recovered third-party artwork is used (see ADR-010 era screensaver spec).

## Windows SDK / system libraries

Kaeru calls documented Windows APIs (`powrprof`, `wtsapi32`, `dwmapi`,
`user32`, `shell32`, and the Win32 registry). These are part of Windows and
are not redistributed.
