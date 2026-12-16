# Kaeru — Project Specification Digest

> **Historical planning document (v0.1.1, 2026-11-15).** This digest describes
> the original six-module, Linux-targeted plan approved for implementation in
> late 2026. The current stable release is **0.3.2** (Linux amd64 and Windows
> x64), which exposes Keep Awake, Screen Saver, Settings, Diagnostics, and
> About; Focus Timer, Work Log, and Reports are preserved but not exposed.
> See `README.md`, `docs/release-notes-0.3.2.md`, and
> `docs/architecture.md` for current product documentation. The specification
> and protocol below belong to the historical documentation package under
> `archive/documentation-packages/Kaeru_Documentation_Package_v0.1.1/` when
> that local ignored archive is present (see `docs/legacy/README.md`), not to
> files required by this tree.

**Status:** historically USER APPROVED — 2026-11-15 (see historical documentation package)
**Historical specification:** `archive/documentation-packages/Kaeru_Documentation_Package_v0.1.1/MASTER_SPECIFICATION.md` (KAE-SPEC-001 v0.1.1; local ignored archive)
**Historical operating protocol:** `archive/documentation-packages/Kaeru_Documentation_Package_v0.1.1/AGENT_OPERATING_PROTOCOL.md` (local ignored archive)
**Execution authorization:** user instruction dated 2026-11-15 — WP-00…WP-07 autonomous execution within safety boundaries.

## Product mission (binding)

Lightweight, Linux-native desktop utility that helps its owner prevent unwanted automatic system sleep, optionally keep the display awake, run timed keep-awake sessions, organize focused work and breaks, record and review work hours honestly, start after graphical login only when explicitly enabled, and be controlled from a tray icon where supported — with independently enable/disableable modules.

**Central principle: keeping the computer awake must never be mistaken for the user working.**

## Hard prohibitions (binding)

No mouse jigglers, fake input, presence falsification, hidden monitoring, screenshots, keyloggers, browser history collection, payroll/invoicing, cloud requirement, employer dashboard, telemetry by default, account requirement, root/privileged daemon for normal operation, or machine-wide power-setting changes.

## Version 1.0 required scope

Packaging (maintainable `.deb`, launcher, icons), Keep Awake (manual toggle, timed sessions, verified native inhibition), tray + visible fallback, user-controlled autostart, Focus timer (countdown + Pomodoro), Work Log (manual start/pause/stop, projects, local history), Reports (daily/weekly totals, filters, CSV), safety (release inhibitors on disable/exit, conservative crash recovery), independent module switches, diagnostics, tests with real evidence.

## Platform baseline

- Linux target: Ubuntu 24.04 LTS `amd64` (Debian `.deb`); the current tested
  environment remains Pop!_OS 22.04 LTS (Ubuntu 22.04 base), GNOME 42, X11,
  Qt 6.2.4.
- Windows target: Windows 11 x64 primary, Windows 10 x64 21H2+ best effort;
  owner-reported daily use, with Windows 10 unverified.
- Ubuntu 24.04, Wayland, and real suspend/resume remain unverified.

## Default stack (approved)

C++17, Qt 6 Widgets, CMake, SQLite (via Qt SQL), Qt Test. Linux adds QtDBus
and Debian debhelper. Windows adds Qt 6.5+ for `QStyleHints`, native Win32
adapters, and Inno Setup packaging.

## Requirement traceability IDs

KAE-PROD-001, KAE-SAFE-001, KAE-AWAKE-001/002, KAE-LIFE-001, KAE-UI-001, KAE-FOCUS-001, KAE-WORK-001, KAE-DATA-001, KAE-REPORT-001, KAE-PRIV-001, KAE-PKG-001, KAE-TEST-001, KAE-REL-001 — tracked in `docs/traceability.md`.
