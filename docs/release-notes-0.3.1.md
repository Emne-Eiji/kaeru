# Kaeru 0.3.1 — First integrated release candidate

**Status:** release candidate; not published. The latest published release is
`v0.2.0-3`.

Kaeru 0.3.1 is the first integrated Linux and Windows release candidate. It
keeps the 0.3.0 feature set and corrects the version handling used when an
older instance survives an upgrade.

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

Linux amd64:

```bash
sudo apt install ./kaeru_0.3.1_amd64.deb
```

Windows x64: use `kaeru-0.3.1-windows-x64-setup.exe` (per-user installer) or
`kaeru-0.3.1-windows-x64-portable.zip`. The Windows binaries are unsigned;
SmartScreen warnings are expected.

## Validation status

- Linux: 0.3.1 is built and tested on Pop!_OS 22.04 with Qt 6.2.4. The Debian
  package metadata and lintian results are recorded in the local validation
  report. Actual installation and GUI/tray acceptance remain owner-verified.
- Windows 11 x64: **not built or validated for 0.3.1 yet**. The source is
  prepared for the remote Windows CI handoff in `docs/windows-validation.md`.
- Not verified: Windows 10, Ubuntu 24.04, Wayland, other desktop/tray hosts,
  real suspend/resume, and audible notification output on every environment.

## Assets

Linux:

- `kaeru_0.3.1_amd64.deb` — SHA-256
  `0d62a957c2ce2af7575e9baeb728dff66c29d0acd429af3703af8d23c166b21c`
  (also in `dist/0.3.1/SHA256SUMS`).

Windows artifacts are not present for 0.3.1 until the remote Windows CI run.

The optional Linux debug-symbol `.ddeb` is not required to use Kaeru.

## Compatibility notes

- Linux GNOME left-click opens the tray menu; the interactive `Kaeru: ON/OFF`
  item is the accepted toggle. This is not a defect and must not be “fixed”
  with desktop extensions or shell modifications.
- Windows display-only mode is delivered as system + display; Windows cannot
  guarantee a display-only hold through the system sleep timeout.
- Windows Modern Standby may end a power request while on battery; Diagnostics
  reports that limitation.
- Native WinRT toasts are not implemented; Windows uses tray notifications and
  the standard notification beep when sound is enabled.

## Issues

Report problems at <https://github.com/Emne-Eiji/kaeru/issues>. Do not publish
this release candidate until the Windows validation and owner approval are
complete.
