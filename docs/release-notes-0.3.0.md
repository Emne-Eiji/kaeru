# Kaeru 0.3.0 — Cross-platform preview

> **Historical draft.** This describes the 0.3.0 builds and is not a published
> release. It is superseded by [0.3.1 release notes](release-notes-0.3.1.md)
> and then by [0.3.2 release notes](release-notes-0.3.2.md); keep it for
> history only.

**Status:** historical release candidate; not published. At the time of this
draft the latest published release was `v0.2.0-3`; the current stable release
is `v0.3.2`.

Kaeru 0.3.0 is the first unified Linux and Windows release. Both platforms use
the same application version and shared Keep Awake core, with native platform
adapters for their respective desktop integrations.

## Highlights

- Linux retains the accepted 0.2.0-3 behaviour: menu-based GNOME tray
  interaction, the `Kaeru` duration submenu, and no redundant tray off action.
- Starting a newer Kaeru while an older build is still running now asks the
  old instance to quit and takes over cleanly, so the About/CLI version
  cannot silently belong to a stale process after an upgrade.
- The About update check now distinguishes a newer release, being up to date,
  having no published stable release, and a check failure. It does not claim
  “up to date” when no published stable release exists.
- Checkboxes now have visible unchecked boundaries, checked marks, disabled
  distinction and keyboard focus in both light and dark themes.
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
sudo apt install ./kaeru_0.3.0_amd64.deb
```

Windows x64: download `kaeru-0.3.0-windows-x64-setup.exe` (per-user installer)
or `kaeru-0.3.0-windows-x64-portable.zip`. The Windows binaries are unsigned;
SmartScreen warnings are expected.

## Validation status

- Linux: 0.3.0 builds cleanly with Qt 6.2.4 on Pop!_OS 22.04, 20/20 automated
  tests pass, and the Debian package is lintian-clean. Actual installation and
  GUI/tray acceptance remain owner-verified.
- Windows 11 x64: the pre-integration Windows port was built and 21/21 tests
  passed, and the owner reports daily use. The integrated source still needs a
  Windows 11 rebuild and runtime checklist; see `docs/windows-validation.md`.
- Not verified: Windows 10, Ubuntu 24.04, Wayland, other desktop/tray hosts,
  real suspend/resume, and audible notification output on every environment.

## Assets

Linux:

- `kaeru_0.3.0_amd64.deb` — SHA-256
  `9c67a4d4400b1fcbe9fe3f99d8a93df99dc7b2c63e699f47fa53c7535495d1cd`

Windows (pre-integration build; must be regenerated for publication):

- `kaeru-0.3.0-windows-x64-setup.exe` — current prebuild SHA-256
  `76e359fc5db8031a52fe8bf655c38663f521d9d42c9842c860fdf7f892c39b4f`
- `kaeru-0.3.0-windows-x64-portable.zip` — current prebuild SHA-256
  `6199de64c84dfb67af48ffd113d617d47781333f2b73b435d32d551e26457860`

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
this release candidate until the Windows rebuild and owner approval are
complete.