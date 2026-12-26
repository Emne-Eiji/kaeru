<p align="center">
  <img src="resources/icons/frog/png/awake-256.png" alt="Kaeru frog artwork" width="160">
</p>

# Kaeru

**Kaeru** (蛙 — "frog") is a small desktop utility for keeping your computer awake on request. It asks your desktop to prevent automatic sleep and screen blanking for a chosen duration, or until you turn it off, and then releases the request. It is a native Qt 6 Widgets app for Linux and Windows, with a tray icon, a compact command-line interface, and built-in screensavers.

Kaeru is local-first: there is no account, cloud service, telemetry, or simulated keyboard/mouse activity. It uses the desktop's own inhibition mechanisms — `xdg-desktop-portal` with a `systemd-logind` fallback on Linux, and documented Windows power requests on Windows — instead of changing global power settings.

**Kaeru 0.3.2 is the current stable release** for Linux amd64 and Windows x64. Download the packages from the [GitHub Releases page](https://github.com/Emne-Eiji/kaeru/releases). The 0.3.1 pre-release is superseded and kept as historical material.

## Quick tour

These recordings are real captures of the installed Kaeru 0.3.2 app, not mockups. See [docs/screenshots/README.md](docs/screenshots/README.md) for capture and provenance details.

**Keep Awake** — start a 30-minute session and turn it off again:

![Keep Awake workflow: off, 30 minutes active, turn off](docs/media/keep-awake-workflow.gif)

**Screen Saver** — choose a built-in screensaver and adjust its options:

![Screen Saver management page with built-in screensavers and customization](docs/media/screensaver-management.gif)

**Navigation** — move between Keep Awake, Screen Saver, and About:

![Navigation between Keep Awake, Screen Saver, and About](docs/media/application-navigation.gif)

**Neon Horizon** — fullscreen screensaver run:

![Neon Horizon fullscreen screensaver running](docs/media/neon-horizon.gif)

**Color Shift** — fullscreen screensaver run:

![Color Shift fullscreen screensaver transitioning between solid colors](docs/media/color-shift.gif)

## What Kaeru does

### Keep Awake

- **Durations:** 15 minutes, 30 minutes, 1 hour, 2 hours, Indefinitely, or a custom finite duration from 1 minute to 7 days (whole hours and minutes). The same validated selector is used in the main window and the tray.
- **One replaceable session:** choosing a duration while Keep Awake is active replaces the current request instead of stacking timers. **Turn off Keep Awake** releases the request immediately.
- **Remembers your choice:** the last selected duration is reused when toggling Keep Awake from the tray, and persists across restarts.
- **Clear status:** Kaeru distinguishes a requested session from a confirmed inhibition and reports the active backend and any platform limitation in Diagnostics.
- **Command line:** ordinary use does not need a terminal, but the GUI and CLI share the same commands and state. Examples:

  ```bash
  # Linux
  kaeru status --json
  kaeru awake on --duration 30m
  kaeru awake indefinite
  kaeru awake off
  kaeru diagnostics --json
  ```

  On Windows use the console companion `kaeru-cli.exe`; `kaeru.exe` is a GUI-subsystem binary:

  ```powershell
  kaeru-cli.exe status --json
  kaeru-cli.exe awake on --duration 30m --mode both
  kaeru-cli.exe awake indefinite
  kaeru-cli.exe awake off
  kaeru-cli.exe diagnostics --json
  ```

### Screensavers

The **Screen Saver** page sits between **Keep Awake** and **Settings** and is also available from the tray menu. Three built-in screensavers are included:

- **Neon Horizon** — an autonomous pixel-art drive along a coastal road, with a deterministic 240-second day/night cycle, headlights that illuminate the road at night, and a curve-following camera. It currently uses original in-code placeholder artwork; final commissioned artwork is still pending.
- **Color Shift** — cycles through solid colours from a fixed 12-colour catalogue. You can exclude colours from a list (at least one colour always remains enabled), set the hold time from 1 to 60 seconds, choose a transition style (crossfade, fade-through-black, or cut) and duration from 0 to 5 seconds, and use random or sequential order.
- **Black Screen** — a pure black screen with no settings or timer.

How screensavers behave:

- Select a screensaver to see its description and a live preview; the preview only runs while the page is visible.
- Choose **Run** to launch it fullscreen on every display with a shared start time. Any keyboard or mouse input dismisses it after a short grace period.
- Screensavers stop when the system suspends and do not restart automatically.
- Running a screensaver never acquires or releases Keep Awake inhibitions. Screensavers are started manually in 0.3.2; there is no idle auto-activation.

**Screensaver packages** are data-only ZIP files (a `manifest.json`, a `preview.png`, and optional `resources/`) imported with **Import…**. A package can only configure one of the built-in renderers; it cannot supply executable code, scripts, or libraries. Import checks the archive layout, size and path limits, the renderer allow-list, configuration ranges, and SHA-256 checksums, then installs atomically. Imported packages are shown as **unverified** — a matching checksum proves file integrity, not trust. Kaeru never downloads packages automatically. **Remove** deletes an imported package's files and saved settings. See [docs/screensaver-packages.md](docs/screensaver-packages.md) for the format.

### Tray menu

The tray menu is compact and reflects live Keep Awake state:

- A status item shows `Kaeru: ON` or `Kaeru: OFF` with a detail line (remaining time, `Indefinite`, or `Inactive`). The status item toggles Keep Awake using the last selected duration.
- A duration submenu offers 15 minutes, 30 minutes, 1 hour, 2 hours, Indefinitely, and `Custom…`.
- Actions are **Screen Saver**, **Open Kaeru**, **Settings**, and **Quit Kaeru**.

Platform behaviour follows each desktop:

- **Linux/GNOME:** left-clicking the tray icon opens the menu, so the `Kaeru: ON/OFF` status row is the toggle. The duration submenu is titled `Kaeru`, and there is no separate off action. GNOME's DBusMenu draws plain text, so the status dot carries the green/red state colour while the text stays in the panel's normal colour.
- **Windows:** left-clicking the tray icon toggles Keep Awake (with a 250 ms debounce); right-clicking opens the menu, which also has **Turn Keep Awake off**. On Windows 11 a new icon may appear in the taskbar overflow; Kaeru shows a one-time hint, and you can drag the frog onto the visible taskbar.

### Navigation, settings, and diagnostics

The main window has five pages in the sidebar: **Keep Awake**, **Screen Saver**, **Settings**, **Diagnostics**, and **About**. Use `Ctrl+1` through `Ctrl+5` to switch pages or `Ctrl+,` to open Settings. Closing the window hides Kaeru to the tray while the tray icon is available.

- **Settings → Startup:** opt-in **Start Kaeru after login** and **Start Keep Awake when Kaeru starts**. On Windows, Kaeru also reports when its own startup entry is stale or disabled in Windows Settings and offers **Repair startup entry**; it never enables itself silently.
- **Settings → Notifications:** enable desktop notifications, play a sound with notifications (the standard Windows notification beep on Windows), and notify when a timed Keep Awake session ends.
- **Settings → Appearance:** **System**, **Light**, and **Dark** themes, applied immediately and remembered. System follows the desktop colour scheme.
- **Settings → Data:** shows the configuration and data folders. **Delete all Kaeru data…** asks for confirmation twice, releases active requests, deletes only Kaeru's own configuration, data, and cache directories, and asks you to restart Kaeru to start fresh.
- **Diagnostics:** shows which inhibition capabilities are available, the active backends and bindings, and the configuration/data/cache locations. On Windows, display-only mode is mapped to system + display because Windows power requests cannot guarantee a display-only hold through the system sleep timeout; Modern Standby may also end a request on battery. Diagnostics reports these limits instead of hiding them.
- **About:** shows the app version, license, repository link, acknowledgements, and **Check for Updates**. The update check queries the official GitHub Releases API, ignores drafts and pre-releases, and only reports whether a newer published stable release exists and links to it. It never downloads or installs packages, and it does not claim an update status after a failed or unavailable check.

## Installation

### Windows

Download from the [Releases page](https://github.com/Emne-Eiji/kaeru/releases):

- **`kaeru-0.3.2-windows-x64-setup.exe`** — per-user installer (`%LOCALAPPDATA%\Programs\Kaeru`). It needs no elevation, creates a Start Menu shortcut, and never enables autostart itself. Uninstalling preserves your settings and local data.
- **`kaeru-0.3.2-windows-x64-portable.zip`** — extract and run; no installation is required.

Windows 11 x64 is the supported and tested Windows target. Windows 10 x64 is not tested and is not claimed as supported. The Windows build requires Qt 6.5 or newer for system colour-scheme tracking (build details and Qt 6.8.3/MinGW 13.1 instructions are in [README-Windows.md](README-Windows.md)). Windows binaries are unsigned, so SmartScreen warnings are expected.

### Linux (Debian/Ubuntu amd64)

Download **`kaeru_0.3.2_amd64.deb`** from the [Releases page](https://github.com/Emne-Eiji/kaeru/releases).

Graphical installer:

1. Open the downloaded `.deb` file in your file manager.
2. Choose **Install** in your distribution's package installer and authenticate if prompted.
3. Launch **Kaeru** from the application menu.

Or install from a terminal:

```bash
sudo apt install ./kaeru_0.3.2_amd64.deb
```

The optional `kaeru-dbgsym_*.ddeb` contains debug symbols only and is not needed to run Kaeru. A desktop with Qt 6 (6.2 or newer) is required. `xdg-desktop-portal` is recommended: it provides display-awake inhibition and is the primary sleep-inhibition backend. If the portal is unavailable, Kaeru falls back to a `systemd-logind` `sleep:block` inhibitor for system sleep, but keeping the display awake requires the portal.

## Compatibility

| Platform / capability | Status |
|---|---|
| Pop!_OS 22.04 LTS / Ubuntu 22.04 base, GNOME 42, X11, amd64 | 0.3.2 builds and automated tests pass; the Debian package is lintian-clean and installs successfully, reporting `kaeru 0.3.2`. Full package removal/reinstall lifecycle and independent GUI/tray validation are not recorded. |
| Windows 11 x64 | 0.3.2 Release build and 27/27 automated test suites pass (verified 16 December 2026 with an isolated test home). The installed 0.3.2 app was exercised for CLI/version reporting, Keep Awake activation and turn-off, GUI navigation, and fullscreen screensaver runs. |
| Windows 10 x64 | Not tested; not claimed as supported. |
| Ubuntu 26.04 LTS amd64 | .3.2 builds and automated tests pass; the Debian package is lintian-clean and installs successfully, reporting `kaeru 0.3.2`. |
| Wayland sessions | Not verified. Validation was performed on X11. |
| Other desktop environments / tray hosts (KDE Plasma, Debian 13, arm64) | Not evaluated. |
| Real suspend/resume cycle | Not verified on either platform. |
| Multi-monitor setups | Not verified. |
| Audible notification playback | Not independently verified; Windows requests the standard notification beep when sound is enabled. |

See [docs/windows-validation.md](docs/windows-validation.md), [docs/testing.md](docs/testing.md), and [docs/release-notes-0.3.2.md](docs/release-notes-0.3.2.md) for the evidence and its limits. Passing automated tests does not by itself claim user acceptance.

## Privacy and security

- **Local-first:** no accounts, cloud service, analytics, or telemetry.
- **No input simulation:** Kaeru never synthesizes keyboard or mouse activity.
- **No global power-setting changes:** it uses temporary inhibition or power requests and does not rewrite your power plan.
- **Local storage:** settings are stored in `$XDG_CONFIG_HOME/kaeru/kaeru.conf` on Linux or `%APPDATA%\Kaeru\kaeru.ini` on Windows. Imported screensaver packages live under Kaeru's local data directory. Autostart entries are created only when you explicitly enable them.
- **One user-initiated network action:** **Check for Updates** on the About page contacts `https://api.github.com/repos/Emne-Eiji/kaeru/releases` and reports the result; it never downloads or installs anything. Opening repository or license links opens them in your browser. Kaeru makes no other network requests at runtime.
- **Data controls:** **Delete all Kaeru data…** asks twice, releases active requests, and removes only Kaeru's own configuration, data, and cache directories. Uninstalling the package or app preserves your data. On Windows, the installer's uninstaller removes only its own startup entry and `StartupApproved` state, not your settings.
- **Screensaver package safety:** packages cannot execute code. Import validates structure, configuration, and checksums, and the app labels imported packages as unverified because integrity is not trust.
- **Diagnostics and IPC:** Diagnostics reports backend/capability state and paths, not private content. Linux IPC is scoped to the user's D-Bus session; Windows uses a same-user local named pipe.

See [docs/privacy.md](docs/privacy.md) for the full data and network notes.

## Known limitations

- Screensavers are manual-run only in 0.3.2; there is no idle auto-activation.
- Neon Horizon currently renders original in-code placeholder artwork. Final artwork with documented provenance is still pending.
- Focus Timer, Work Log, and Reports are not exposed in the 0.3.2 GUI or CLI. Their source and tests are preserved, and the Work Log database is not opened or modified.
- On Linux/GNOME, left-clicking the tray icon opens the menu and the status row is the toggle; GNOME's plain-text DBusMenu also limits per-word tray styling.
- Windows display-only mode is implemented as system + display, and Modern Standby may end a power request while on battery. Native WinRT toast notifications are not implemented; Windows uses tray notifications and the standard notification beep when sound is enabled.
- Windows binaries are unsigned (SmartScreen warnings are expected). Windows 10, Ubuntu 24.04, Wayland, other desktop/tray hosts, multi-monitor setups, real suspend/resume, and audible notification output remain unverified.
- Imported screensaver packages are local-file imports only, are never downloaded automatically, and are shown as unverified.

## License and acknowledgements

Kaeru is free software licensed under the **GNU General Public License, version 3 or later**. See [LICENSE](LICENSE) for the full text and [debian/copyright](debian/copyright) for Linux package notices.

The original frog artwork is © 2026 Emne and is used unchanged under the same GPL-3.0-or-later terms as the project. Kaeru is built with Qt 6; Linux inhibition uses xdg-desktop-portal and systemd-logind, and Windows inhibition uses documented Windows power requests. Third-party components, including vendored QuaZip 1.4 sources for screensaver package import, are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Thanks to the GNOME, XDG, Qt, and Microsoft developer communities.

## Issues and contributions

Report bugs and feature requests in the [issue tracker](https://github.com/Emne-Eiji/kaeru/issues). Contributions are welcome through issues and pull requests; for substantial changes, please open an issue first.

## Documentation

- [Windows usage and build guide](README-Windows.md)
- [Release notes for 0.3.2](docs/release-notes-0.3.2.md)
- [Changelog](CHANGELOG.md)
- [Screensaver package format](docs/screensaver-packages.md)
- [Privacy and data management](docs/privacy.md)
- [Testing and validation evidence](docs/testing.md)
- [Windows validation record](docs/windows-validation.md)
- [Architecture](docs/architecture.md)
- [Screenshot and GIF provenance](docs/screenshots/README.md)
- [Legacy materials archive](docs/legacy/README.md)
- [Releases](https://github.com/Emne-Eiji/kaeru/releases)
