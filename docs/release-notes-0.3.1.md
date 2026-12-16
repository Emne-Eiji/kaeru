# Kaeru 0.3.1 — Cross-platform Preview

> **Historical pre-release.** Published 8 December 2026 as a pre-release and
> superseded by the stable 0.3.2 release (15 December 2026). Kept for history;
> see [0.3.2 release notes](release-notes-0.3.2.md) for current capabilities.

**Status:** published pre-release (8 December 2026); **superseded by 0.3.2**.
Kaeru 0.3.1 was a preview release for Linux amd64 and Windows x64, not a
stable release.

Kaeru 0.3.1 is the first integrated Linux and Windows preview release. It
keeps the 0.3.0 feature set and corrects the version handling used when an
older instance survives an upgrade. Download the packages from the
[GitHub Releases page](https://github.com/Emne-Eiji/kaeru/releases).

## Highlights

- Single-instance upgrades now use ordinary semantic version ordering:
  - a newer build replaces an older running instance;
  - the same version forwards activation and keeps the primary instance;
  - an older launch does not replace a newer primary.
- The same-semver legacy-protocol workaround introduced for two 0.3.0 builds
  was removed. There is no special handshake or legacy marker.
- `kaeru::compareVersions()` is the shared comparator for single-instance
  takeover and the update checker.
- Linux retains the accepted 0.2.0-3 behaviour: menu-based GNOME tray
  interaction, the `Kaeru` duration submenu, and no redundant tray off action.
- Native Windows x64 port: documented Windows power requests, suspend/resume
  handling, WTS lock observation, named-mutex single instance with a local
  command pipe, per-user HKCU autostart with `StartupApproved` repair, tray
  notifications, and DWM dark title bars.
- Timed, indefinite, and custom keep-awake sessions, with one replaceable
  request and last-duration persistence.
- GUI Keep Awake, Settings, Diagnostics, and About pages; System/Light/Dark
  themes; read-only GitHub Releases update check.
- Focus Timer, Work Log, and Reports remain deferred; their source and any
  existing data are preserved.

## Install

### Debian / Ubuntu (amd64)

Download `kaeru_0.3.1_amd64.deb` from the
[GitHub Releases page](https://github.com/Emne-Eiji/kaeru/releases), then:

```bash
sudo apt install ./kaeru_0.3.1_amd64.deb
```

### Windows 11 x64

Download `kaeru-0.3.1-windows-x64-setup.exe` (per-user installer, no
elevation) or `kaeru-0.3.1-windows-x64-portable.zip` from the
[GitHub Releases page](https://github.com/Emne-Eiji/kaeru/releases).

The Windows binaries are unsigned; SmartScreen warnings are expected. Verify
your download against `SHA256SUMS.txt` before running it:

```powershell
Get-FileHash .\kaeru-0.3.1-windows-x64-setup.exe -Algorithm SHA256
```

## Validation status

### Windows 11 x64

Windows 0.3.1 was built and validated on Windows 11 x64 at commit
`37681350535398f46a936c29b2b93f366bc1b661`.

- Release build with Qt 6.8.3 and MinGW GCC 13.1.0: 167/167 build steps,
  0 errors.
- Full CTest: 23/23 suites pass. Focused `test_version` 11/11,
  `test_singleinstance` 9/9 and `test_updates` 16/16.
- Version `0.3.1` confirmed in the CLI, status and diagnostics output, the
  GUI About page, the executable version resource and the installer product
  version.
- Verified at runtime: CLI durations, replacement, off and expiry; themes;
  autostart with scratch registry keys; single-instance forwarding; tray
  toggle, menu, presets and quit; notification delivery on timed expiry;
  settings persistence across restart; portable ZIP launch; and the installer
  lifecycle (install 0.3.0, upgrade to 0.3.1, launch, uninstall, reinstall,
  uninstall).
- The pre-existing 0.3.0 installation, settings and autostart entry were
  restored and verified by hash after testing.

### Linux

- 0.3.1 is built and tested on Pop!_OS 22.04 with Qt 6.2.4. The main Debian
  package is lintian-clean.
- Installation, removal and GUI/tray acceptance of the installed package
  have not been independently verified.

## Known limitations

The following behaviours and validation gaps are known limitations of this release:

- **Windows 10 was not tested.** Windows validation was performed on
  Windows 11 x64 only.
- **Windows binaries are unsigned.** Authenticode status is `NotSigned`;
  SmartScreen warnings are expected.
- **Real suspend/resume behaviour was not independently validated** on
  either platform. The app reports its power-request bindings, but no
  physical sleep cycle was exercised.
- **Audible Windows notification playback was not confirmed.** The expiry
  notification was confirmed in the Windows notification center, but the
  test machine's volume was muted.
- **The Windows tray tooltip and custom-duration dialog were not fully
  machine-verified.** The tooltip text is not exposed through UI Automation,
  and the custom-duration dialog was not exercised; timed durations were
  validated through the CLI and presets.
- **Live older-running-version to newer-version takeover was covered by unit
  tests, not a live 0.3.0-to-0.3.1 runtime test.** The version-ordering rules
  are covered by `test_singleinstance`.
- **Linux Ubuntu 24.04 and Wayland remain unverified.**

## Compatibility notes

- Linux GNOME left-click opens the tray menu; the interactive `Kaeru: ON/OFF`
  item is the accepted toggle. This is not a defect and must not be “fixed”
  with desktop extensions or shell modifications.
- Windows display-only mode is delivered as system + display; Windows cannot
  guarantee a display-only hold through the system sleep timeout.
- Windows Modern Standby may end a power request while on battery;
  Diagnostics reports that limitation.
- Native WinRT toasts are not implemented; Windows uses tray notifications.
  The application can request the standard Windows notification sound when
  enabled, but audible playback was not verified during 0.3.1 validation.

## Assets

- `kaeru_0.3.1_amd64.deb` — Linux amd64 package.
  SHA-256: `0d62a957c2ce2af7575e9baeb728dff66c29d0acd429af3703af8d23c166b21c`
- `kaeru-0.3.1-windows-x64-setup.exe` — Windows x64 per-user installer.
  SHA-256: `4d9c9cfe6708c490a0d991fa251ba0b176e3d008bdc44bac9c5f33a66271a628`
- `kaeru-0.3.1-windows-x64-portable.zip` — Windows x64 portable build.
  SHA-256: `f15100b1fa2431a8c09bf858678afeec1cf30b890a063a78439c97d99156a182`
- `SHA256SUMS.txt` — SHA-256 checksums for all three assets.

The optional Linux debug-symbol `.ddeb` is not required to use Kaeru and is
not part of this release.

## Issues

Report problems at <https://github.com/Emne-Eiji/kaeru/issues>.
