# Changelog

All notable changes to Kaeru are documented here. Format: Keep a Changelog 1.1; versioning: SemVer.

## [0.3.2] - 2026-12-15

### First stable release
- Kaeru 0.3.2 is the first stable release. The 0.3.1 pre-release remains published as historical material and is superseded by this version.

### Added
- Screen Saver page (between Keep Awake and Settings, with a tray action above Open Kaeru) and three built-in screensavers: Neon Horizon (autonomous pixel-art coastal drive with a 240-second day/night cycle), Color Shift (solid colours with exclusion list, hold time, transition style/duration, random or sequential order), and Black Screen.
- Fullscreen screensaver host on every display with a shared start epoch, live bounded preview, and safe dismissal. Screensavers never acquire or release Keep Awake inhibitions; on system suspend they stop and do not auto-restart.
- Declarative screensaver packages: data-only ZIP archives (`manifest.json`, `preview.png`, optional `resources/`) imported by the user, validated against a sealed renderer allow-list with SHA-256 integrity checks, size/path limits, and atomic install/rollback. See `docs/screensaver-packages.md`.
- Neon Horizon currently uses original in-code placeholder artwork; final commissioned artwork with documented provenance is still pending (see `THIRD_PARTY_NOTICES.md`).

## [0.3.1] - 2026-12-08

### Release
- Published 0.3.1 as a cross-platform pre-release for Linux amd64 and Windows x64.
- Windows 0.3.1 was built and validated on Windows 11 x64; Windows 10 remains untested.

### Version correction
- Set the integrated product version to **0.3.1** so ordinary semantic version ordering distinguishes this build from the 0.3.0 builds.
- Removed the same-version legacy-protocol detection introduced to work around two different 0.3.0 builds sharing one version: the `VersionQuery` classifier, the Windows legacy marker, and their regression tests.
- Restored the simple Windows version query (`__version__`, then `status --json` as an ordinary fallback) and centralized version comparison in `kaeru::compareVersions()`.
- Single-instance takeover now asks an older running instance to quit, leaves a same-version instance to forward activation, and never replaces a newer primary. The update checker uses the same comparison.
- Aligned the application, Debian package, AppStream, manpage and current documentation on 0.3.1.

## [0.3.0] - 2026-12-04

### Unified cross-platform release
- One repository and one shared Qt 6 application, versioned **0.3.0** for both Linux and Windows. The shared core, application, UI and tests now select native platform adapters at configure time.
- Linux retains the accepted 0.2.0-3 behaviour, including the GNOME menu-based tray interaction, the `Kaeru` duration submenu, and no redundant tray off action. Windows keeps its native left-click toggle and `Turn Keep Awake off` action.
- The Linux build keeps the Qt 6.2 floor; the Windows build requires Qt 6.5+ for `QStyleHints` colour-scheme tracking (ADR-009).

### Windows platform release
- Native Windows x64 build (Windows 11 primary, Windows 10 21H2+ best effort) with the same Keep Awake model as Linux: documented `PowerCreateRequest`/`PowerSetRequest` requests, accurate effective-capability reporting, and re-acquisition after resume.
- Platform adapters moved behind shared interfaces: Windows power requests, `WM_POWERBROADCAST` + `RegisterSuspendResumeNotification`, WTS session-lock observation, named-mutex single instance with a local-pipe JSON control transport, HKCU Run autostart with `StartupApproved` diagnostics/repair, tray notifications, and `QStyleHints` colour-scheme following.
- `kaeru.exe` remains the GUI tray app; `kaeru-cli.exe` is a console companion that forwards the same commands and returns meaningful exit codes. Second `--background` launches exit silently; a plain second launch activates the running window.
- Windows tray menu: plain-text status, left-click toggle with a 250 ms debounce, duration choices, Turn Keep Awake off, Open Kaeru, Settings, and Quit. A one-time hint explains the Windows 11 notification-area overflow.
- Windows resources: multi-resolution frog `.ico`, `PerMonitorV2` manifest, version resource generated from `PROJECT_VERSION`, AUMID `io.github.kaeru.Kaeru`, and a DWM immersive dark title bar that also applies to dialogs.
- Settings > Startup reflects the real HKCU Run entry, including stale paths and Windows-disabled startup entries, and offers an explicit repair action.
- Packaging: portable ZIP staging with `windeployqt`, per-user Inno Setup script (no elevation, Start Menu AUMID shortcut, data preserved on uninstall), and SHA-256 sums. Code signing remains a release-pipeline step.

### Cross-platform repairs
- Corrected Linux adapter method definitions after the platform-interface split, so the Linux target compiles again.
- Kept Windows-only startup-repair and diagnostic controls out of the Linux Settings page.
- Made the About acknowledgement text platform-aware.
- Added Windows power-monitor failure detail to suspend/resume diagnostics.
- Corrected the Windows CLI so `status` and `diagnostics` honour `--json` and otherwise print the human-readable result.
- Implemented the Windows notification's "Play a sound" option using the standard Windows notification beep.
- Centralized the application version in `kaeru::applicationVersion()` so About, CLI, status and the control service cannot diverge.
- Added a cross-platform outdated-instance takeover: launching a newer build asks an older running instance to quit and then becomes primary, preventing an upgrade from silently showing the old version in About.
- Reworked the update check to use the GitHub releases list and report four distinct outcomes: newer version available, already up to date, no published stable releases, and request/API failure. Drafts and prereleases remain outside the published-release policy.
- Added explicit shared checkbox indicator styling with visible unchecked boundaries, checked marks, disabled distinction and keyboard focus in both light and dark themes.
- Aligned the application, Debian package, AppStream, manpage and current documentation on version 0.3.0.

### Known Windows limitations
- Display-only mode is reported and implemented as system + display, because Windows cannot guarantee a display-only hold through the system sleep timeout.
- Modern Standby may end a request while on battery; Diagnostics says so instead of hiding it.
- Native WinRT toasts are not implemented in 0.3.0; notifications use tray balloons (the portable build has no Start Menu shortcut).
- The Windows binaries are unsigned; SmartScreen warnings are expected.

## [0.2.0-3] - 2026-11-17

### WP-08 — tray interaction and unified timer selection
- Tray status is now an interactive two-line item: `Kaeru: ON`/`OFF` with a green/red state indicator and a smaller gray detail line (`1h 24m remaining`, `Indefinite`, `Inactive`, `Starting…`). The old `Turn off Kaeru` action is removed; the status item toggles using the last selected duration.
- Left-click the tray icon to toggle; right-click opens the existing compact menu. Duration submenu is `Kaeru` with 15 minutes, 30 minutes, 1 hour, 2 hours, Indefinitely and `Custom…` immediately below Indefinitely. No “Keep Awake” wording in the tray.
- Shared `AwakeDuration` model used by tray and GUI: custom hours/minutes (finite, 1 minute to 7 days, matching existing CLI limits), validation, persistence of the last selection across OFF/ON and restarts, fresh timer on reactivation, and immediate restart when the duration changes while active.
- Custom duration is available in both the tray and the main GUI through one validated dialog. Corrupt stored tokens fall back to 1 hour.

### WP-09 — main GUI refinement
- Removed the File menu; navigation is Keep Awake, Settings, Diagnostics, About. Quit remains only in the tray. Window title is exactly `Kaeru`; default size 1100×760, minimum 900×650, with saved size/position restored safely on-screen.
- About is a separate page with unchanged official frog artwork, version, description, GPL-3.0-or-later license, acknowledgements, the official repository link and a `Check for Updates` action against GitHub Releases. It never claims “up to date” after a failed, rate-limited, malformed or 404 response.
- Light/Dark/System themes now apply immediately through a complete palette and stylesheet (sidebar, cards, inputs, tables, menus, dialogs, scrollbars, tooltips) and persist across restarts; `System` follows the desktop portal color scheme.
- Build targets: Qt Network for update checks; new unit suites for duration, persistence, update parsing, theme and window restore.

### Fixed
- System tray menu reflects live Keep Awake state instead of freezing at its initial state (shipped in 0.2.0-2). Status, activation, release, expiry, failure/denial and Pause All refresh the icon and menu together.
- Tray wording shortened to `Kaeru` / `Kaeru: ON` / `Kaeru: OFF`; the optional `.ddeb` contains debug symbols only, not the application.

### Added
- `TrayMenuState`/`decideTrayMenuState()` with data-driven `test_traystate` coverage for all effective wake states and the interactive status/detail lines.

## [0.1.1] — 2026-11-15

### Added
- WP-01 design package: architecture, ADR-001..007, UI/UX specification, capability matrix, privacy/testing/traceability documents, research register.
- WP-02 implementation: core library (types, clocks, inhibition registry/coordinator, timer engine, focus controller, app state, capability registry), platform adapters (portal/logind inhibition, logind power monitor, lock monitor, notifications, autostart, single instance, theme watcher), app layer (Application, CommandRouter, ControlService over D-Bus, CLI parser, paths, settings), storage layer (SQLite WAL database, versioned migrations, project/session repositories, CSV export with formula-injection protection), UI shell (main window, six pages, tray controller with fallback, themes, original SVG icon set), desktop entry + AppStream metainfo.
- WP-03 (partial): tray verified live (SNI item, tooltip, DBusMenu); single-instance forwarding verified live; autostart backend sandbox-verified; `docs/evidence-wp03.md`. Packaging blocked on `sudo apt install debhelper lintian devscripts` (password unavailable this session).
- WP-04: focus notifications (interval completion + keep-awake expiry) with policy-gated quiet hours (pure `core/NotifyPolicy.h`, unit-tested via test_notify) and optional XDG `sound-name` hint; quiet-hours window (from/to) configurable in Settings; focus widgets seeded from persisted settings; real notification captured via dbus-monitor (docs/evidence-wp04.md).
- WP-05: Work Log end-to-end — WorkSessionManager (start/pause/resume/stop, transactional project switch, single active session, suspend/lock boundary pause, 60 s recovery checkpoints), Application storage wiring (SQLite + versioned migrations at startup), real WorkLogPage, `kaeru work start|pause|resume|stop` over D-Bus, conservative crash recovery (never invents work; checkpoints never duplicate report entries), focus intervals recorded to `focus_sessions` (no double counting). Native lifecycle + crash-recovery evidence in docs/evidence-wp05.md.
- WP-06: reports — real ReportsPage (date range + project filters, daily totals with break/paused split, project breakdown, focus achieved time), `SessionRepository::totalsByProject`/`focusTotals`, real `kaeru export --format csv` CLI/D-Bus export (row-count summary, filename convention `kaeru-worklog-YYYYMMDD-YYYYMMDD.csv`), CSV formula-injection guard verified natively; docs/evidence-wp06.md.
- WP-07: hardening + release candidate — clean from-scratch Release build (zero warnings with -Wall -Wextra -Wpedantic), 12/12 test suites green, hardening audit (no network/telemetry/process-spawn; parameterized SQL; 0600 private data files), idle resource measurement (RSS 55.6 MB flat; 0.26% of one core over 300 s idle), staged Linux tarball + SHA-256 in `dist/`, final delivery report `docs/delivery-report.md`.
- Official frog icon identity (ADR-008): awake/focused/sleep expressions integrated into tray (dynamic, safety-first precedence), launcher, window and About view; artwork preserved byte-identical in `resources/icons/frog/`; tray verified live with accurate state tooltips in all states; test_traystate suite added (13/13 total).
- Debian packaging complete: `kaeru_0.1.1-1_amd64.deb` (debhelper + cmake, lintian-clean except informational first-upload note), frog icons installed at hicolor locations (SVG + PNG fallbacks), manpage, no maintainer scripts (user data preserved structurally); packaged binary verified via extraction; dpkg-database lifecycle tests pending root (evidence-wp03.md).
- Repository bootstrap (kaeru/), build system skeleton.

### Fixed
- SettingsPage: loading the settings view no longer persists not-yet-loaded widget state (checkbox `toggled` handlers clobbered quiet hours to false/00:00 at every launch — caught by the quiet-hours native test). All seeding is signal-blocked now. Same fix applied to FocusPage seeding (spinbox minimums were overwriting user settings on launch).
- Single-instance: `tryAcquire` used `AllowReplacement` (second launch could take over the bus name instead of forwarding) and treated the non-error "name taken" reply as success (`registerService` returns `ServiceNotRegistered` as a *valid* reply). Both fixed; second launch now forwards and exits 0 (verified live; `docs/evidence-wp03.md` §2).
- `InhibitionCoordinator::effectiveState` now reports module/pause-gated requested capabilities (suppression/module-disable/Pause All report Inactive, not Unsupported); Pause All clears interrupted requests so they are never auto-restarted (spec §7).
- `FocusController::pause()` computed remaining time after switching to Paused (froze 0 instead of the real remainder).
- `SessionRepository::appendSegment` treated "no open segment" as an error (first segment of every session was rejected).
- CLI `kaeru quit` expected a QString reply from the void `Quit` method (now uses a raw D-Bus message call).
- Timer totals use ROUND() on julianday deltas (floating-point truncation lost 1 ms per segment).

### Notes
- Specification 0.1.1 approved by user (2026-11-15); WP-00…WP-07 execution authorized the same date.

## [0.1.0] — 2026-11-15 (pre-release milestones)

### Added
- WP-00 environment investigation report (read-only).
