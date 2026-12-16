<p align="center">
  <img src="resources/icons/frog/png/awake-256.png" alt="Kaeru frog artwork" width="160">
</p>

# Kaeru

**Kaeru** (蛙 — "frog") is a lightweight Qt 6 desktop utility for timed
keep-awake sessions. It asks the desktop to prevent automatic system sleep and
screen blanking for a chosen duration, then releases the request when the time
is up or when you turn it off.

Kaeru is GUI-first and local-first: no account, cloud service, telemetry, or
synthesized input activity. It uses the desktop's own inhibition mechanisms —
`xdg-desktop-portal` Inhibit with a `systemd-logind` fallback on Linux, and
documented Windows power requests on Windows — instead of changing global
power settings.

**Kaeru 0.3.2 is the first stable release**, available for Linux
amd64 and Windows x64. It supersedes the
0.3.1 pre-release, which remains available as historical material; Windows
11 x64 is the validated Windows environment. Download the
packages from the
[GitHub Releases page](https://github.com/Emne-Eiji/kaeru/releases).

> **Windows:** this repository contains the native Windows port (Qt 6 +
> power requests, tray app, per-user autostart, console companion). See
> [README-Windows.md](README-Windows.md) for build and usage details.

## Why Kaeru?

Laptops and desktops often suspend or blank the screen while a download,
build, or long-running task still needs the machine awake. Changing global
power settings is persistent and easy to forget. Kaeru provides a temporary,
revocable request with an honest view of what the desktop actually confirmed.

## What it does

- **Timed Keep Awake:** 15 minutes, 30 minutes, 1 hour, 2 hours,
  Indefinitely, or a custom finite duration.
- **Custom durations:** whole hours and minutes, from 1 minute to 7 days.
  The same validated selector is used in the GUI and the tray.
- **One active session:** choosing a new duration replaces the current
  request instead of stacking timers.
- **Remembers your last duration:** the last choice survives turning Keep
  Awake off, restarting the app, and rebooting.
- **Honest status:** Kaeru distinguishes a requested session from one the
  desktop confirmed, and shows the active backend and any limitation.
- **Compact tray menu:** live `Kaeru: ON` / `Kaeru: OFF` status with remaining
  time, duration menu, Open Kaeru, Settings, and Quit Kaeru.
- **Five GUI pages:** Keep Awake, Screen Saver, Settings, Diagnostics, and About.
- **Screen Saver page:** preview and run built-in screensavers (Neon Horizon,
  Color Shift, Black Screen), adjust per-screensaver options, and import
  data-only screensaver packages. Screensavers never change Keep Awake state.
- **Themes:** System, Light, and Dark, applied immediately and remembered.
- **Update check:** the About page compares the installed version with the
  official GitHub Releases page and links to the release; it does not install
  packages automatically.

Focus Timer, Work Log, and Reports are deferred in this release. Their source
and existing data are preserved, but they are not exposed in the GUI or CLI.

## Screenshots

| Keep Awake page | Tray status menu |
|---|---|
| ![Kaeru Keep Awake page](docs/screenshots/main-window.png) | ![Kaeru tray menu showing ON state](docs/screenshots/tray-menu.png) |

| Duration menu | About page |
|---|---|
| ![Kaeru tray duration menu](docs/screenshots/tray-durations.png) | ![Kaeru About page](docs/screenshots/about.png) |

These are unmodified crops of Kaeru running on the tested GNOME session. The
frog artwork is Kaeru's original identity, used unchanged. No Windows
screenshot is published in this preview release; the Windows UI uses the same
shared pages and the native Windows tray menu.

## Installation

### Windows

Download `kaeru-0.3.2-windows-x64-setup.exe` (per-user installer) or
`kaeru-0.3.2-windows-x64-portable.zip` from the
[Releases page](https://github.com/Emne-Eiji/kaeru/releases). The installer
creates a Start Menu shortcut; the portable ZIP needs no installation. See
[README-Windows.md](README-Windows.md) for build, CLI, autostart, and
limitation details.

### Linux (Debian/Ubuntu)

#### Graphical installer (recommended)

1. Download `kaeru_0.3.2_amd64.deb` from the
   [Releases page](https://github.com/Emne-Eiji/kaeru/releases).
2. Open the downloaded file in your file manager.
3. Choose **Install** in your distribution's package installer and
   authenticate if prompted.
4. Launch **Kaeru** from the application menu.

The optional `kaeru-dbgsym_*.ddeb` contains debug symbols only. It is not
needed to use Kaeru.

#### Terminal alternative (optional)

```bash
sudo apt install ./kaeru_0.3.2_amd64.deb
```

A desktop with Qt 6 is required. `xdg-desktop-portal` is recommended; Kaeru
falls back to a logind `sleep:block` inhibitor for system sleep when the
portal is unavailable, but display-awake inhibition requires the portal.

## Usage

### Keep Awake

Open **Kaeru** from the application menu. On the **Keep Awake** page, choose
a duration or open **Custom…** to enter hours and minutes. Selecting a
duration starts a fresh session; selecting another one while active replaces
it. **Turn off Keep Awake** releases the inhibition immediately.

The last selected duration is reused whenever the tray status item starts a
new session. Turning Keep Awake off does not erase that choice.

After an upgrade, starting a newer Kaeru asks an older running instance to
quit and then becomes primary. A same-version launch forwards activation to
the running instance, and an older launch does not displace a newer primary.
This prevents the About page or CLI from silently reporting the version of a
stale process left over from the previous installation.

### Tray

The tray menu is intentionally compact:

- `Kaeru: ON` / `Kaeru: OFF` plus a detail line showing remaining time,
  `Indefinite`, or `Inactive`. The status item toggles Keep Awake.
- A duration submenu with 15 minutes, 30 minutes, 1 hour, 2 hours,
  Indefinitely, and `Custom…`.
- Open Kaeru, Settings, and Quit Kaeru.

Platform differences are intentional:

- **Linux/GNOME:** the duration submenu is titled `Kaeru`; there is no
  redundant “Turn Keep Awake off” action. GNOME opens the menu on a tray
  left-click, so the accepted interaction is the menu-based status toggle.
- **Windows:** left-clicking the tray icon toggles Keep Awake; right-click
  opens the menu, which includes `Turn Keep Awake off`, the duration submenu,
  Open Kaeru, Settings, and Quit Kaeru.

Physical tray-icon click behavior follows the desktop environment. Do not
expect Windows-style left-click toggling on GNOME; this is an accepted
platform limitation, not a defect.

### Settings and diagnostics

**Settings** offers opt-in autostart switches, notification options, and the
System / Light / Dark appearance selector. **Diagnostics** reports which
inhibition capabilities are available and shows live backend bindings and
paths without exposing private task data.

**About** shows the version, license, acknowledgements, the official
repository link, and a `Check for Updates` action. It never claims the
installed version is current after a failed or unavailable check.

### Command line (optional)

Ordinary use does not require a terminal. For scripting:

```bash
kaeru status --json
kaeru awake on --duration 30m
kaeru awake indefinite
kaeru awake off
kaeru diagnostics --json
```

## Compatibility

| Item | Status |
|---|---|
| Pop!_OS 22.04 (Ubuntu 22.04 base), GNOME 42, X11, Qt 6.2.4 | 0.3.2 builds and automated tests pass; the Debian package is lintian-clean; installed-package acceptance is by the owner after installation |
| Debian/Ubuntu `.deb` build on that environment | Package built and metadata-checked; installation, removal and GUI/tray acceptance have not been independently verified |
| Windows 11 x64 | Validated for 0.3.2: Release build, 27/27 automated suites, and GUI, CLI, tray, autostart, notification, persistence, portable-package and installer-lifecycle checks (see [Windows validation](docs/windows-validation.md)) |
| Windows 10 22H2/21H2 | Not verified |
| Ubuntu 24.04 | Not verified |
| Wayland | Not verified |
| Other desktop environments and tray hosts | Not verified |
| Real suspend/resume | Not verified on either platform |
| Audible notification playback | Not independently observed; Windows uses the standard notification beep |

See [docs/testing.md](docs/testing.md) and
[docs/capability-matrix.md](docs/capability-matrix.md) for the evidence and
test boundaries.

## Privacy and operation

- No accounts, cloud service, analytics, or telemetry.
- No synthesized keyboard or mouse activity.
- No changes to global power-management settings.
- Configuration is stored locally in Kaeru's own config directory.
- Update checks contact the official GitHub Releases API and only report or
  link; they never download or install packages.

## Known limitations

- Focus Timer, Work Log, and Reports are deferred and remain hidden.
- Screen savers are manual-run only in this release (no idle auto-activation).
  Neon Horizon currently renders with development placeholder artwork;
  final original artwork pending commissioned replacements (see
  THIRD_PARTY_NOTICES.md). Imported screensaver packages are local-file
  imports only and are shown as unverified; a valid checksum proves
  integrity, not trust.
- On Linux/GNOME, tray-icon left-click opens the menu; the menu status item
  is the accepted toggle. Windows keeps its native left-click toggle.
- GNOME's DBusMenu renders plain text, so the status dot carries green/red
  state color and the text itself remains the panel's normal text color.
- 0.3.2 is the first stable release. Ubuntu 24.04, Wayland, and
  real suspend/resume remain unverified.
- Windows 10 is not verified. Windows binaries are unsigned; SmartScreen
  warnings are expected.
- Native WinRT toast notifications are not implemented; Windows uses tray
  notifications. The application can request the standard Windows notification
  sound when enabled, but audible playback was not verified during 0.3.1
  validation.

## License and acknowledgements

Kaeru is free software licensed under the **GNU GPL v3 or later**. See
[LICENSE](LICENSE) for the full text and
[debian/copyright](debian/copyright) for package-level notices.

The original frog artwork is © 2026 Emne and is licensed under the same
GPL-3.0-or-later terms as the project. It is used unchanged. Kaeru is built
with Qt 6. Linux inhibition relies on xdg-desktop-portal and systemd-logind;
Windows inhibition uses documented Windows power requests. Thanks to the
GNOME, XDG, Qt, and Microsoft developer communities.

## Issues and contributions

Please report bugs and feature requests in the
[issue tracker](https://github.com/Emne-Eiji/kaeru/issues). Contributions are
welcome through issues and pull requests; repository conventions are in
[AGENTS.md](AGENTS.md). For substantial changes, please open an issue first.

## Documentation

- [Testing and acceptance evidence](docs/testing.md)
- [Windows validation record](docs/windows-validation.md)
- [0.3.2 release notes](docs/release-notes-0.3.2.md)
- [0.3.1 release notes](docs/release-notes-0.3.1.md)
- [Legacy materials archive](docs/legacy/README.md)
- [Technical architecture](docs/handoff/KAERU_TECHNICAL_ARCHITECTURE.md)
- [Open issues and limitations](docs/handoff/KAERU_OPEN_ISSUES.md)
- [Icon assets and provenance](docs/icon-assets.md)
- [Privacy notes](docs/privacy.md)
- [Release downloads](https://github.com/Emne-Eiji/kaeru/releases)
