# Kaeru on Windows 10 and Windows 11

> **Historical note:** this document is the pre-implementation Windows
> assessment. A native Windows port was subsequently implemented in 0.3.x;
> 0.3.2 is the current stable release for Linux amd64 and Windows x64. See
> `README.md`, `docs/windows-validation.md`, and `docs/testing.md` for the
> recorded build/test evidence and the remaining validation gaps; statements
> below about “no Windows build” refer to the assessment date, not the current
> tree.

## Port, packaging, and release assessment

| | |
|---|---|
| **Prepared** | 2 December 2026 |
| **Repository** | [`Emne-Eiji/kaeru`](https://github.com/Emne-Eiji/kaeru) |
| **Snapshot analysed** | `main` at `e5b9293` (17 November 2026), version **0.2.0** |
| **Primary target** | **Windows 11 x64**, current supported release (25H2 or later) |
| **Secondary target** | **Windows 10 22H2 x64**, best-effort (the OS is out of support) |
| **Document status** | Source and vendor-documentation analysis. **No Windows build or runtime test has been performed yet.** |

### How to read the evidence labels

This report follows Kaeru's own honesty rule: a capability is not "supported" until it has been run on the target and the result recorded.

| Label | Meaning |
|---|---|
| **[source]** | Confirmed by reading the Kaeru 0.2.0 source tree in this snapshot. |
| **[docs]** | Confirmed against Microsoft, Qt, or packaging-tool documentation. |
| **[planned]** | Recommended design or work item; not implemented or tested. |
| **[verify]** | Must be checked on real Windows 10/11 hardware before release. |

> **Bottom line.** Kaeru is a strong candidate for a Windows port. The product logic is portable; the Linux coupling is concentrated in a small platform layer. Expect roughly **85–90 % C++ reuse**, **1,500–2,000 lines of new Windows platform code**, and **500–800 lines of new tests**. A focused Qt/Windows developer can reach code-complete in **3–4 weeks** and a signed public release in **6–9 weeks**. The hard parts are not the keep-awake logic: they are Windows' Modern Standby battery rules, tray discoverability, and code-signing/SmartScreen.

---

## Contents

1. [Executive summary](#1-executive-summary)
2. [Scope and target definition](#2-scope-and-target-definition)
3. [What Kaeru is today](#3-what-kaeru-is-today)
4. [Portability assessment: what carries over](#4-portability-assessment-what-carries-over)
5. [Windows target architecture](#5-windows-target-architecture)
6. [Subsystem design](#6-subsystem-design)
7. [Build system changes](#7-build-system-changes)
8. [Packaging and distribution](#8-packaging-and-distribution)
9. [Test and validation plan](#9-test-and-validation-plan)
10. [Risks, limitations, and honest claims](#10-risks-limitations-and-honest-claims)
11. [Phased implementation plan](#11-phased-implementation-plan)
12. [Concrete file-level change list](#12-concrete-file-level-change-list)
13. [Release checklist](#13-release-checklist)
14. [Decisions and open questions](#14-decisions-and-open-questions)
15. [Appendices](#15-appendices)

---

## 1. Executive summary

### 1.1 At a glance

| Question | Answer |
|---|---|
| **Can Kaeru run on Windows?** | Yes. The core state machine, timer model, storage layer, and Qt Widgets UI are portable. Only the platform adapters and the IPC/packaging layers are Linux-specific. |
| **How much can be reused?** | About **85–90 %** of the C++ source. The 799-line `src/platform` layer is the main exception, plus roughly 300–500 lines of D-Bus wiring and build/packaging rules. |
| **What must be written from scratch?** | Windows power-request backend, suspend/resume and session-lock monitors, single-instance/IPC transport, console CLI path, registry autostart, Windows notifications, theme/DPI glue, Windows resources, installer, signing, and CI. |
| **Biggest technical risk** | Windows can terminate power requests on Modern Standby battery after five minutes past the sleep timeout, and on any user-initiated sleep. Kaeru must disclose this and re-acquire on resume; it cannot override it. |
| **Biggest release risk** | Code signing and SmartScreen reputation. An unsigned installer will warn; an OV/EV certificate or an OSS signing service is needed for a frictionless download. |
| **Recommended stack** | C++17, Qt 6.12.x (last Qt series documented to support Windows 10), Qt Widgets, MSVC 2022, CMake + Ninja, Windows SDK 10.0.22621+. |
| **Recommended packaging** | Per-user Inno Setup installer (no admin) plus a portable ZIP. MSI only on request; MSIX/Store not in v1. |
| **Effort** | **20–31 person-days** of focused engineering, **24–37 with contingency**, plus signing lead time. Calendar: **6–9 weeks** to a signed public release; **2–3 weeks** to a usable unsigned MVP. |

### 1.2 What "done" means

A Windows release is done when all of the following are true:

1. `kaeru.exe` builds with MSVC, has no QtDBus dependency, and passes the existing 20 unit-test suites on Windows.
2. Timed and indefinite Keep Awake sessions hold `PowerRequestSystemRequired` and, where requested, `PowerRequestDisplayRequired`; `powercfg /requests` shows Kaeru and the requests disappear on off/expiry.
3. Suspend/resume, lock/unlock, single instance, CLI, autostart, notifications, dark/light theme, and tray behaviour have been exercised on real Windows 11 hardware.
4. A per-user installer installs without elevation, creates a Start Menu shortcut, preserves user data on upgrade/uninstall, and is Authenticode-signed and timestamped.
5. A portable ZIP works without installation, with documented notification limitations.
6. Windows 10 22H2 has been tested on a best-effort basis and its support status is stated plainly.
7. The README, `docs/windows.md`, capability matrix, validation evidence, known limitations, and SHA-256 checksums are published with the release.
8. No claim of "prevents sleep" is made without the Modern Standby, user-initiated-sleep, and display-only caveats.

### 1.3 The shortest correct summary

Kaeru does not need a rewrite. It needs a **platform transplant**:

- Keep the `kaeru_core` product logic and the `kaeru_ui` Qt Widgets presentation.
- Replace `xdg-desktop-portal`/`systemd-logind` inhibition with **Windows power requests**.
- Replace D-Bus single-instance/IPC with a **named mutex + local socket**.
- Replace XDG autostart with the **HKCU Run key**.
- Replace freedesktop notifications with **Windows toasts (or tray balloons as fallback)**.
- Replace the Debian package with **Inno Setup + portable ZIP**, and sign it.

---

## 2. Scope and target definition

### 2.1 Product scope being ported

Kaeru **0.2.0** is a Keep Awake-only release. Focus Timer, Work Log, and Reports are compiled and tested but deliberately deferred; the UI and CLI do not expose them. The Windows port should preserve that scope. Re-enabling those modules is a separate product decision and should not be bundled into the first Windows release.

The Windows release therefore needs feature parity with the Linux 0.2.0 surface:

- Timed Keep Awake: 15 min, 30 min, 1 h, 2 h, indefinite, custom 1 min–7 days.
- One replaceable session; no stacked timers.
- Honest requested-vs-effective status, backend identity, limitation text.
- Tray icon with status, duration menu, Open, Settings, Quit.
- Fallback window when no tray is available.
- Settings: autostart, start-awake-at-login, notifications, sound, theme, window geometry.
- Diagnostics: backend/capability state and platform limitations.
- About: version, license, update check.
- CLI: `status`, `diagnostics`, `awake on/off/indefinite`, `open`, `quit`, JSON output, documented exit codes.
- Local-only operation: no account, cloud, telemetry, or synthesized input.

### 2.2 Target matrix

| Target | Support level | Rationale |
|---|---|---|
| **Windows 11 x64, 25H2 or later** | **Primary, fully supported** | Current consumer/enterprise platform; Qt and Windows APIs are fully available. |
| Windows 11 x64, 24H2 | Regression-tested where still in support | Many machines remain on 24H2; test if it is in the support window for the intended audience. |
| **Windows 10 22H2 x64** | **Best-effort, labelled** | The last Windows 10 release. Consumer support ended 2025-10-14; consumer ESU ended 2026-10-13. Qt 6.12 is the last Qt series documented to support Windows 10. |
| Windows 11 ARM64 | Optional, post-1.0 | Qt supports it; x64 emulation also works. Not required for the first release. |
| Windows 10 ARM64 / 32-bit x86 | Not targeted | Niche, and Qt 6 Windows builds are effectively x64/ARM64. |

**Recommendation:** Declare Windows 11 supported and Windows 10 "runs, best-effort, no OS security updates". Do not silently imply Windows 10 is a first-class supported OS in 2027.

### 2.3 Explicit non-goals for the first Windows release

- Blocking lid close, power button, or Start > Sleep. Kaeru's spec forbids circumventing explicit user action, and Windows terminates power requests on user-initiated sleep anyway.
- Preventing screensaver/lock policy or bypassing the lock screen.
- Mouse jiggling, fake input, presence falsification, or hidden monitoring.
- Machine-wide power-plan changes or a Windows service/driver.
- MSIX/Microsoft Store packaging (it conflicts with HKCU Run autostart and adds identity/signing complexity).
- Auto-update/self-update. The existing About-page update check is enough for v1.
- Re-enabling Focus/Work Log/Reports.

---

## 3. What Kaeru is today

### 3.1 Code and layer inventory

The snapshot contains **100 source files / 9,019 lines** under `src`, plus **20 test files / 2,511 lines** under `tests/unit`.

| Layer | Files | Lines | Qt dependencies | Portability |
|---|---:|---:|---|---|
| `src/core` | 28 | 2,191 | Qt Core | **Portable**; only `Clock.cpp` has a Linux branch. |
| `src/storage` | 10 | 1,214 | Qt Core, Qt Sql | **Portable**; one POSIX-permission assumption. |
| `src/platform` | 16 | 799 | Qt Core, Qt DBus | **Linux-only**; full replacement. |
| `src/app` | 19 | 2,220 | Qt Core, DBus, Network | **Mostly portable**; `main.cpp`, `ControlService`, `Paths` need work. |
| `src/ui` | 27 | 2,595 | Qt Widgets/Gui | **Mostly portable**; `TrayController` and `Theme` need Windows branches. |
| `tests/unit` | 20 | 2,511 | Qt Test | **Mostly portable**; a few platform expectations. |

The CMake target graph is:

```
kaeru (executable)
  └── kaeru_ui        (Widgets, Gui)
        └── kaeru_app (Core, DBus, Network)
              ├── kaeru_platform (Core, DBus)
              │     └── kaeru_core
              └── kaeru_storage (Core, Sql)
                    └── kaeru_core
```

`kaeru_core` is deliberately free of DBus/SQL/Widgets, which is why the port can keep the product logic intact.

### 3.2 Platform coupling inventory

Every Linux-specific file and its Windows counterpart:

| Linux file | Lines | Responsibility | Windows replacement |
|---|---:|---|---|
| `src/platform/PortalInhibitBackend.{h,cpp}` | 41 + 204 | `xdg-desktop-portal` Inhibit; async request handle | `WindowsInhibitBackend` (power request) |
| `src/platform/LogindInhibitBackend.{h,cpp}` | 31 + 116 | `systemd-logind` Inhibit pipe fd | same backend, no fallback needed |
| `src/platform/LogindPowerMonitor.{h,cpp}` | 20 + 14 | `PrepareForSleep` signal | `WindowsPowerMonitor` (power broadcast + message window) |
| `src/platform/LockMonitor.{h,cpp}` | 24 + 43 | GNOME ScreenSaver / logind `LockedHint` | `WindowsLockMonitor` (`WTSRegisterSessionNotification`) |
| `src/platform/Notifications.{h,cpp}` | 24 + 43 | `org.freedesktop.Notifications` | `WindowsNotifications` (toast + tray-balloon fallback) |
| `src/platform/AutostartBackend.{h,cpp}` | 22 + 70 | XDG `.desktop` autostart | `WindowsAutostartBackend` (HKCU Run key) |
| `src/platform/SingleInstance.{h,cpp}` | 24 + 40 | D-Bus name ownership | `WindowsSingleInstance` (named mutex + local socket) |
| `src/platform/ThemeWatcher.{h,cpp}` | 27 + 56 | portal colour-scheme | `QStyleHints::colorScheme` + DWM dark title bar |
| `src/app/ControlService.{h,cpp}` | 42 + 142 | D-Bus control interface | `LocalControlServer` + shared `CliRunner` |
| `src/app/main.cpp` | 184 | GUI/CLI entry, D-Bus registration | platform-split GUI and CLI entry points |
| `src/ui/TrayController.cpp` | ~350 | DBusMenu detection, rich-text status | Windows plain-text menu + tray branches |
| `src/app/Paths.cpp` | 46 | XDG paths | `%APPDATA%` / `%LOCALAPPDATA%` |
| `src/core/Clock.cpp` | 101 | `CLOCK_BOOTTIME` | `QueryInterruptTime` / `GetTickCount64` |
| `src/app/Settings.cpp`, `src/storage/Database.cpp` | 132 / — | `0600` permission call | guard; per-user ACLs already isolate |
| `CMakeLists.txt` | 150 | QtDBus, Debian install rules | platform-conditional targets, Windows resources |
| `debian/`, `*.desktop`, `*.metainfo.xml`, `kaeru.1` | — | Linux packaging | Windows packaging (keep Linux files for Linux builds) |

### 3.3 What is genuinely Linux-specific

The product concepts are not Linux-specific:

- `Capability::SystemSleep` and `Capability::SessionIdle` map cleanly to Windows system/display power requests.
- The `InhibitionBackend` contract (acquire → activated/failed/lost → release) fits a Windows power-request handle.
- The honest-status model maps to `powercfg /requests` and API success/failure.
- The timer model uses wall-clock deadlines and a boot-time clock, both of which have Windows equivalents.

The Linux-specific parts are the **mechanism**, not the **model**.

### 3.4 Build and packaging coupling

`CMakeLists.txt` currently:

- requires `Qt6::DBus` unconditionally;
- builds `kaeru_platform` from the eight Linux adapters;
- applies `-Wall -Wextra -Wpedantic` unconditionally (invalid for MSVC);
- installs a `.desktop` file, AppStream metadata, a man page, and hicolor icons;
- has no Windows resource, manifest, icon, or deploy step.

The Debian packaging (`debian/`) and the `.desktop`/metainfo/man page are Linux-only and should be excluded from the Windows build rather than deleted.

### 3.5 Tests

The 20 suites are:

`clocks`, `registry`, `coordinator`, `timerengine`, `focus`, `worklog`, `storage`, `csv`, `cliparser`, `notify`, `workmanager`, `reports`, `traystate`, `manualawake`, `icons`, `awakeduration`, `settings`, `updates`, `theme`, `windowgeometry`.

Most are pure Qt/C++ and should compile on Windows with little or no change. The known exception is `test_clocks.cpp`, which asserts `BootTimeSource::available` on Linux; it needs a platform guard and a Windows expectation. `QT_QPA_PLATFORM=offscreen` is available on Windows, so the CTest environment can stay similar.

## 4. Portability assessment: what carries over

### 4.1 Carry-over inventory

| Component | Files | Portability | Work required |
|---|---|---|---|
| Core data model and state | `Types.*`, `AppState.*`, `CapabilityRegistry.*` | **Unchanged** | None. |
| Inhibition state machine | `InhibitionRegistry.*`, `InhibitionCoordinator.*`, `InhibitionBackend.*`, `FakeInhibitionBackend.*` | **Unchanged** | None; the Windows backend implements the existing interface. |
| Timer and session logic | `TimerEngine.*`, `ManualAwakeSession.*`, `AwakeDuration.*`, `Duration.*`, `FocusController.*` | **Unchanged** | None for Keep Awake; Focus stays deferred. |
| Tray presentation logic | `TrayState.*` | **Unchanged** | None; it is a pure mapping function. |
| Notification policy | `NotifyPolicy.*` | **Unchanged** | None. |
| Storage | `Database.*`, `Migrations.*`, `ProjectRepository.*`, `SessionRepository.*`, `CsvExport.*` | **Portable** | Guard the POSIX permission call; Work Log remains deferred. |
| GUI pages and widgets | `src/ui/pages/*`, `src/ui/widgets/*`, `CustomDurationDialog.*` | **Portable** | Visual/DPI QA; no functional rewrite. |
| Main window | `MainWindow.*`, `WindowGeometry.h` | **Portable** | Minor: DWM dark title bar, multi-monitor/DPI geometry checks. |
| Icons and artwork | `src/ui/Icons.*`, `resources/icons/frog/**` | **Portable** | Add a multi-resolution `.ico`; keep the PNGs and SVGs. |
| Command handlers | `CommandRouter.*`, `CliParser.*` | **Portable** | Add a shared `CliRunner`/formatting helper for the console transport. |
| Settings | `Settings.*` | **Portable** | Windows INI path, permission guard, autostart semantics. |
| Update checker | `UpdateChecker.*` | **Portable** | Filter GitHub assets for the Windows build; do not offer a `.deb`. |
| Tests | `tests/unit/**` | **Mostly portable** | Fix `test_clocks`; add Windows backend/IPC/autostart tests. |
| Docs, license, identity | `README.md`, `LICENSE`, `docs/**`, frog artwork | **Carry over** | Add Windows sections/ADRs; keep GPL-3.0-or-later and the frog identity. |

### 4.2 Carry-over with adaptation

| File / area | Adaptation |
|---|---|
| `src/app/main.cpp` | Remove unconditional DBus; split GUI and console entry points; set AUMID; attach console only if using a single binary. |
| `src/app/Application.cpp` | Use a platform factory; rename the logind-specific power monitor to a generic `PowerMonitor`; add resume re-acquisition and Windows limitation text. |
| `src/app/Paths.cpp` | `%APPDATA%\Kaeru` for settings, `%LOCALAPPDATA%\Kaeru` for data/cache; keep the `KAERU_TEST_HOME` sandbox. |
| `src/app/Settings.cpp` | Keep `QSettings::IniFormat`; guard `QFile::setPermissions` on Windows. |
| `src/storage/Database.cpp` | Same permission guard; no schema change. |
| `src/core/Clock.cpp` | Add a `Q_OS_WIN` boot-clock branch using `QueryInterruptTime` (or `GetTickCount64`). |
| `src/ui/TrayController.cpp` | Compile out the StatusNotifierWatcher query; force plain text on Windows; decide left-click behaviour; add tray-overflow onboarding. |
| `src/ui/Theme.cpp` | Use `QStyleHints::colorScheme`; add DWM dark title bar; respect high contrast. |
| `src/app/ControlService.*` | Keep for Linux; exclude from Windows and replace with `LocalControlServer`. |
| `CMakeLists.txt` | Conditional QtDBus/platform sources, MSVC flags, Windows resources, deploy/install rules. |
| `tests/unit/test_clocks.cpp` | Guard the Linux expectation; expect the Windows boot clock to be available. |
| `README.md`, `docs/testing.md`, `docs/capability-matrix.md` | Add Windows install/usage/limitations and honest evidence rows. |

### 4.3 From-scratch inventory

| New component | Approx. LOC | Responsibility |
|---|---:|---|
| `WindowsInhibitBackend` | 250–350 | `PowerCreateRequest` / `PowerSetRequest` / `PowerClearRequest`, capability mapping, handle lifecycle, resume recreation. |
| `WindowsPowerMonitor` | 150–220 | Hidden top-level message window, `WM_POWERBROADCAST`, `RegisterSuspendResumeNotification`, AC/DC changes, Modern Standby diagnostics. |
| `WindowsLockMonitor` | 100–150 | `WTSRegisterSessionNotification`, `WM_WTSSESSION_CHANGE`, lock/unlock signals. |
| `WindowsMessageWindow` | 120–180 | Shared native hidden window, WndProc, message routing, cleanup. |
| `WindowsSingleInstance` | 100–150 | Named mutex, primary/secondary detection, local-socket forwarding. |
| `LocalControlServer` | 180–250 | `QLocalServer`, same-user access, newline-delimited JSON, command dispatch, timeouts. |
| `CliRunner` | 120–180 | Shared CLI parsing/formatting/exit codes for the console binary and server. |
| `WindowsAutostartBackend` | 120–180 | HKCU Run read/write/delete, quoting, stale-path repair, `StartupApproved` diagnostics. |
| `WindowsNotifications` | 180–280 | Tray-balloon baseline; WinRT toast with AUMID; settings/permission checks; fallback. |
| `WindowsTheme` / DWM helpers | 80–120 | `QStyleHints`, dark title bar, high-contrast detection. |
| `WindowsPaths` | 40–60 | Known-folder paths and test sandbox. |
| Build/packaging | 300–500 | `.rc`, manifest, `.ico`, CMake, Inno script, deploy, CI. |
| Windows tests | 400–700 | Fake power API, IPC protocol, autostart, CLI, clock, theme. |

Total new code: roughly **2,000–3,000 lines**, of which about **1,500–2,000** are platform/runtime code. That is a modest addition to a 9,000-line source tree.

### 4.4 Reuse estimate, with the denominator stated

Of the 9,019 lines under `src`:

- ~2,191 core lines: ~97 % reusable (only the boot-clock branch).
- ~1,214 storage lines: ~99 % reusable.
- ~2,595 UI lines: ~90 % reusable (tray/theme/window polish).
- ~2,220 app lines: ~75 % reusable (`main`, `ControlService`, `Paths`, parts of `Application`).
- ~799 platform lines: 0 % reusable as-is.

Weighted reuse is approximately **85–88 %**. The report rounds to **85–90 %** and treats the platform layer plus IPC/build/packaging as the real port.

### 4.5 Hidden portability issues to fix early

These are easy to miss and will bite during the first Windows build:

1. **QtDBus is not available on Windows.** `find_package(Qt6 ... DBus)` fails before compilation. The platform layer and `kaeru_app` must not link it on Windows, and every `#include <QDBus...>` in shared code must be guarded or moved.
2. **`std::cout` in a GUI-subsystem executable goes nowhere.** `--help`, `--version`, and CLI output disappear when `kaeru.exe` is built with `WIN32_EXECUTABLE`. Either ship a console-subsystem CLI binary or call `AttachConsole(ATTACH_PARENT_PROCESS)` and reopen `stdout`/`stderr`.
3. **`QFile::setPermissions(ReadOwner|WriteOwner)` is not a POSIX `0600` on Windows.** It is effectively a read-only toggle; do not claim file-level 0600 protection. Per-user `%APPDATA%`/`%LOCALAPPDATA%` ACLs are the actual isolation boundary.
4. **`CLOCK_BOOTTIME` has no direct Windows equivalent.** `QueryInterruptTime` includes sleep/hibernation and is the closest match; `GetTickCount64` is a fallback. `QueryUnbiasedInterruptTime` explicitly excludes sleep and is the wrong choice for the boot clock.
5. **QMenu does not render HTML in action text.** The Linux `TrayController` has a "Qt-hosted menu" branch that sets `<span>`/`<br>` markup. On Windows that would appear as literal tags. Force the plain-text path (`Kaeru: ON — 1h 24m remaining`) and keep the rich detail in the tooltip and main window.
6. **StatusNotifierWatcher is a Linux concept.** Remove the `org.kde.StatusNotifierWatcher` query from the Windows path; `QSystemTrayIcon` uses `Shell_NotifyIcon` directly.
7. **Tray click conventions differ.** Kaeru's left-click toggles Keep Awake. Windows users often expect left-click to open the window. Decide deliberately (see §14) and test double-click behaviour; Windows can emit `Trigger` around `DoubleClick`, causing two toggles.
8. **Windows 11 hides new tray icons by default.** `QSystemTrayIcon::show()` succeeds, but the icon may be in the overflow flyout. The app cannot force it onto the taskbar.
9. **`QStandardPaths::GenericConfigLocation` on Windows is Local, not Roaming.** If settings should roam with the profile, use `AppDataLocation`/`%APPDATA%` explicitly; use `AppLocalDataLocation`/`%LOCALAPPDATA%` for the database and cache.
10. **The update checker currently returns the latest GitHub release regardless of platform.** If the latest release is a Linux `.deb`, the Windows About page would link to the wrong artifact. Filter assets by platform.
11. **The app ID is a D-Bus name on Linux and must become an AppUserModelID on Windows.** Keep the string `io.github.kaeru.Kaeru`, but it must be set on the process and on the Start Menu shortcut for toasts.
12. **`QApplication::setDesktopFileName` is a Linux desktop-integration hint.** It is harmless on Windows but should be guarded or ignored.
13. **Test environment separators.** `set_tests_properties(... ENVIRONMENT "A=1;B=2")` is a CMake list, which is correct on Windows; do not replace it with a literal semicolon string.
14. **Case and path separators.** Any hard-coded `/` in paths, `QDir` assumptions, or case-sensitive comparisons will surface on Windows. Use `QDir::toNativeSeparators` only for display/registry; keep Qt paths with `/` internally.
15. **Line endings and encoding.** The source contains UTF-8 punctuation; compile with `/utf-8` and keep the repository UTF-8. Do not let an editor convert the tree to CRLF inconsistently.

---

## 5. Windows target architecture

### 5.1 Layering

```
┌─────────────────────────────────────────────────────────────┐
│ kaeru_ui        Qt Widgets: pages, tray, dialogs, theme     │
├─────────────────────────────────────────────────────────────┤
│ kaeru_app       Application wiring, settings, commands,     │
│                 update check, CLI runner                    │
├──────────────────────────────┬──────────────────────────────┤
│ kaeru_core                   │ kaeru_storage                │
│ state, timers, coordinator,  │ SQLite schema/migrations     │
│ capability model, policy     │ (Work Log deferred)          │
├──────────────────────────────┴──────────────────────────────┤
│ kaeru_platform (selected at configure time)                  │
│  Linux: portal + logind + DBus + XDG                         │
│  Windows: power requests + WTS + WinRT/balloon + registry    │
│           + mutex/QLocalServer + DWM                         │
└─────────────────────────────────────────────────────────────┘
```

The important change is not "add Windows files"; it is **stop leaking platform types into shared code**. `Application` should see only generic interfaces:

```cpp
// src/platform/Platform.h  (proposed)
std::unique_ptr<InhibitionBackend> createInhibitionBackend(QObject* parent);
std::unique_ptr<PowerMonitor>      createPowerMonitor(QObject* parent);
std::unique_ptr<LockMonitor>       createLockMonitor(QObject* parent);
std::unique_ptr<Notifications>     createNotifications(QObject* parent);
std::unique_ptr<AutostartBackend>  createAutostartBackend(QObject* parent);
std::unique_ptr<ThemeWatcher>      createThemeWatcher(QObject* parent);
std::unique_ptr<SingleInstance>    createSingleInstance(QObject* parent);
```

`PowerMonitor` is a small rename/generalisation of the existing `LogindPowerMonitor` interface (`available()`, `preparingForSleep()`, `prepareForSleep(bool)`). `LockMonitor`, `Notifications`, and `AutostartBackend` already have platform-neutral shapes; only their implementations change. `ThemeWatcher` can keep its `ColorScheme` enum but be implemented with `QStyleHints` on Windows.

### 5.2 Linux-to-Windows mechanism map

| Concern | Linux 0.2.0 | Windows target | Primary API |
|---|---|---|---|
| Prevent automatic system sleep | portal `Inhibit` / logind `sleep:block` | System power request | `PowerCreateRequest`, `PowerSetRequest(PowerRequestSystemRequired)` |
| Keep display awake | portal idle flag / logind `idle` (not claimed) | Display power request | `PowerSetRequest(PowerRequestDisplayRequired)` + `PowerRequestSystemRequired` |
| Release | close portal request / fd | Clear + close | `PowerClearRequest`, `CloseHandle` |
| Suspend/resume | logind `PrepareForSleep` | Power broadcast | hidden window + `RegisterSuspendResumeNotification`, `WM_POWERBROADCAST` |
| Lock/unlock | GNOME ScreenSaver / logind `LockedHint` | WTS session notifications | `WTSRegisterSessionNotification`, `WM_WTSSESSION_CHANGE` |
| Boot-time clock | `CLOCK_BOOTTIME` | Interrupt time | `QueryInterruptTime` (fallback `GetTickCount64`) |
| Single instance | D-Bus name ownership | Named mutex | `CreateMutexW` (`Kaeru.SingleInstance`) |
| IPC / CLI | D-Bus control interface | Local socket | `QLocalServer`/`QLocalSocket`, same-user access, NDJSON |
| Autostart | XDG `.desktop` | Registry Run key | `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` |
| Notifications | `org.freedesktop.Notifications` | Toast + balloon fallback | WinRT `ToastNotificationManager`; `QSystemTrayIcon::showMessage` |
| Theme | portal colour-scheme | Qt + DWM | `QStyleHints::colorScheme`, `DwmSetWindowAttribute` |
| File permissions | POSIX `0600` | Profile ACLs | `%APPDATA%`/`%LOCALAPPDATA%`; no explicit DACL for v1 |
| Packaging | debhelper | Inno Setup + ZIP | Inno 6.3+, `windeployqt` |

### 5.3 Threading and event model

- Qt's main thread owns the GUI, tray, timers, and application state.
- Create the hidden native message window on the main thread. `WndProc` runs on the main thread, so it can emit Qt signals directly.
- `WM_POWERBROADCAST`, `WM_WTSSESSION_CHANGE`, `WM_SETTINGCHANGE`, and `WM_DPICHANGED` arrive on the main thread.
- If `PowerRegisterSuspendResumeNotification` with a callback is used instead of a window handle, the callback may run on a system thread. Marshal it with `QMetaObject::invokeMethod(..., Qt::QueuedConnection)`.
- Power-request calls (`PowerCreateRequest`/`PowerSetRequest`/`PowerClearRequest`) are fast; no worker thread is needed.
- Do not block the GUI thread waiting for `powercfg` or a network request. `powercfg /requests` is for manual verification, not an in-app probe.

### 5.4 Error and diagnostics model

Windows APIs return `BOOL`/`HANDLE` and set `GetLastError`. Convert errors with `FormatMessageW` into a human-readable string, and keep the numeric code for diagnostics. For WinRT, keep the `HRESULT`.

The diagnostics page should gain entries for:

| Entry | What it reports |
|---|---|
| `power-requests` | API available, backend ID, active request types, last error, Modern Standby battery caveat. |
| `suspend-events` | Hidden window registered, `RegisterSuspendResumeNotification` result, last suspend/resume event. |
| `screen-lock-detection` | WTS registration result, last lock/unlock event. |
| `notifications` | Toast API availability, AUMID/shortcut presence, system notification setting, fallback in use. |
| `autostart` | Run value path/args, whether it points at the current exe, `StartupApproved` state. |
| `theme` | `QStyleHints::colorScheme`, high-contrast flag, DWM dark-title-bar result. |
| `ipc` | Local server name, listening state, last client result. |

Do not report "active" merely because a request was submitted. Report "active" only after every requested `PowerSetRequest` call returned nonzero. If the display request fails after the system request succeeded, clear the system request and report the failure.

## 6. Subsystem design

### 6.1 Keep-awake inhibition

#### 6.1.1 API choice

| Option | How it works | Advantages | Disadvantages | Verdict |
|---|---|---|---|---|
| **`PowerCreateRequest` + `PowerSetRequest`** | Create a power-request object with a reason; increment `PowerRequestSystemRequired` and/or `PowerRequestDisplayRequired`; clear and close on release. | Per-request handle; explicit lifecycle; reason string appears in `powercfg /requests`; easy to audit; matches Kaeru's honest-status philosophy. | Slightly more code; handle/error management; same Modern Standby limits. | **Recommended.** |
| `SetThreadExecutionState` | Set `ES_CONTINUOUS` + `ES_SYSTEM_REQUIRED` + `ES_DISPLAY_REQUIRED` on the calling thread; clear with `ES_CONTINUOUS`. | Very simple; widely used (including PowerToys Awake). | Thread-affine; no reason string; invisible in `powercfg /requests`; easy to leak if the thread exits or a call fails; harder to model as a binding. | Fallback only. |
| `PowerRequestAwayModeRequired` | Keep the system in away mode on S3. | Media-server use cases. | Wrong semantics for Kaeru; not applicable on Modern Standby; can block user sleep in ways Kaeru must not. | Do not use. |
| `PowerRequestExecutionRequired` | Prevent process suspension by lifetime management. | UWP/background-task scenarios. | Not needed for a desktop tray app; does not replace a system request. | Do not use. |

Microsoft documents that a `PowerRequestDisplayRequired` must be paired with `PowerRequestSystemRequired` "to ensure the display stays on and the system does not enter sleep for the duration of the request" **[docs]**. That single sentence drives the display-mode behaviour below.

#### 6.1.2 Capability mapping

`InhibitionCoordinator` acquires one binding per capability, so the Windows backend receives `Capability::SystemSleep` and/or `Capability::SessionIdle` separately.

| Kaeru mode | Requested capabilities | Windows requests taken | What the user actually gets |
|---|---|---|---|
| `system` | `SystemSleep` | `PowerRequestSystemRequired` | System stays awake; the display may still turn off on the power plan's display timeout. |
| `display` | `SessionIdle` | `PowerRequestSystemRequired` **and** `PowerRequestDisplayRequired` | Display stays on **and** the system stays awake. This is a Windows semantic difference: display-only cannot be guaranteed without a system request. Disclose it. |
| `both` | `SystemSleep` + `SessionIdle` | System request handle(s) + display request handle | Both system and display stay awake. |

The coordinator may create two handles for `both` (one per capability). That is fine: Windows counts requests per object; releasing one leaves the other in force.

The honest-status layer should add a limitation string when the effective set is broader than requested:

> "On Windows, keeping the display on also keeps the system awake. Windows has no display-only request that survives the system sleep timeout."

Do not silently widen the mode without telling the user.

#### 6.1.3 Lifecycle

1. **Acquire**: build a `REASON_CONTEXT` with a localized string such as `Kaeru: keep awake for 1 hour`; call `PowerCreateRequest`.
2. **Set**: call `PowerSetRequest(handle, PowerRequestSystemRequired)`; if display is requested, call `PowerSetRequest(handle, PowerRequestDisplayRequired)`. If any call fails, clear the ones already set, close the handle, and emit `bindingFailed`.
3. **Activate**: only after all required calls succeed, emit `bindingActivated(bindingId)`. Emit it queued (`Qt::QueuedConnection`) so the coordinator's `m_resolving` guard is not re-entered synchronously.
4. **Release**: `PowerClearRequest` for each set type, then `CloseHandle`. Make release idempotent (the coordinator can release twice on shutdown paths).
5. **Shutdown**: clear and close every handle in the destructor (and on `QCoreApplication::aboutToQuit`). Do not rely on process exit alone; explicit cleanup is cheaper to reason about and matches the Linux backend's contract.
6. **Error detail**: include `GetLastError()` and a `FormatMessageW` string. Distinguish "API unavailable" (unsupported), "access denied" (rare; policy/EDR), and "call failed".

#### 6.1.4 Code sketch

```cpp
// WindowsInhibitBackend.cpp (sketch, not final code)
REASON_CONTEXT ctx{};
ctx.Version = POWER_REQUEST_CONTEXT_VERSION;
ctx.Flags   = POWER_REQUEST_CONTEXT_SIMPLE_STRING;
ctx.Reason.SimpleReasonString = const_cast<LPWSTR>(reason.utf16());

HANDLE h = PowerCreateRequest(&ctx);
if (h == INVALID_HANDLE_VALUE) {
    emit bindingFailed(id, /*denied*/ false, winErrorMessage(GetLastError()));
    return;
}

if (!PowerSetRequest(h, PowerRequestSystemRequired)) {
    const DWORD err = GetLastError();
    CloseHandle(h);
    emit bindingFailed(id, false, winErrorMessage(err));
    return;
}

if (wantDisplay && !PowerSetRequest(h, PowerRequestDisplayRequired)) {
    const DWORD err = GetLastError();
    PowerClearRequest(h, PowerRequestSystemRequired);
    CloseHandle(h);
    emit bindingFailed(id, false, winErrorMessage(err));
    return;
}

QMetaObject::invokeMethod(this, [this, id] { emit bindingActivated(id); },
                          Qt::QueuedConnection);
```

Keep the reason string alive for the lifetime of the request object (store a `std::wstring` beside the handle). `PowerCreateRequest` is in `winbase.h`; `PowerSetRequest`/`PowerClearRequest` are in the same family; link `kernel32` (default).

#### 6.1.5 Why this maps well to Kaeru

- `powercfg /requests` shows the caller and the reason string, so the user can independently verify that Kaeru is holding a request **[docs]**. That is the Windows equivalent of Kaeru's "requested ≠ effective" honesty.
- A handle per binding matches `InhibitionBackend::acquire`/`release` exactly.
- Failure and partial activation are detectable synchronously, so the UI can show `Failed` or `PartiallyActive` without guessing.
- A fallback to `SetThreadExecutionState` can be added behind a separate backend ID (`windows-execution-state`) if `PowerCreateRequest` ever fails, but it should be labelled as the legacy path.

#### 6.1.6 What Windows will still override

These are non-negotiable and must be disclosed in the UI, README, and release notes:

| Situation | What happens | Kaeru response |
|---|---|---|
| **Modern Standby on DC (battery)** | System and execution power requests are terminated **5 minutes after the system sleep timeout expires** **[docs]**. | Cannot override. Show a limitation in Diagnostics; re-acquire on resume; consider a battery warning when starting a long/indefinite session. |
| **Modern Standby on AC** | Requests are honored. | Normal operation. |
| **User-initiated sleep** (power button, lid close, Start > Sleep) | Power requests are terminated on entry, except `PowerRequestAwayModeRequired` on traditional S3 **[docs]**. | Do not fight it. On resume, report what happened and re-acquire only if the session is still active. |
| **Critical battery / policy** | The system may hibernate or shut down regardless. | Do not claim protection; release cleanly on exit. |
| **Screensaver / lock policy** | A display request keeps the display awake but does not disable a configured screensaver or lock policy. | Document that Kaeru prevents idle sleep/blanking, not screensaver/lock. |
| **Group Policy / EDR** | May block notifications, Run keys, or power requests. | Surface the failure in Diagnostics; never silently pretend. |

#### 6.1.7 Verification procedure

1. Start a 5-minute `both` session.
2. Open an **elevated** Command Prompt and run `powercfg /requests`.
3. Confirm a `SYSTEM` entry and a `DISPLAY` entry naming Kaeru and the reason string.
4. Turn Keep Awake off; rerun; confirm both entries are gone.
5. Repeat with `system` only: the SYSTEM entry appears, the DISPLAY entry does not.
6. Repeat with `display`: both appear; record the limitation text shown by Kaeru.
7. Let a timed session expire; confirm requests disappear and the expiry notification fires.

`powercfg /requests` normally needs an elevated prompt; do not make the app spawn it. Record the output as release evidence.

---

### 6.2 Suspend, resume, and Modern Standby

#### 6.2.1 Why a hidden window is needed

Windows sends `WM_POWERBROADCAST` to top-level windows. Message-only windows (`HWND_MESSAGE`) do not receive broadcast messages. Create a **hidden top-level window** (`WS_POPUP`, zero size, not visible) and route its `WndProc` into a `WindowsMessageWindow` QObject.

`PBT_APMSUSPEND` is not reliably delivered on Windows 8+ Modern Standby systems unless the app registers for suspend/resume notifications **[docs]**. Call `RegisterSuspendResumeNotification(hwnd, DEVICE_NOTIFY_WINDOW_HANDLE)` (user32) or `PowerRegisterSuspendResumeNotification` (powrprof, callback or window handle) and keep the returned `HPOWERNOTIFY` for cleanup.

#### 6.2.2 Events to handle

| Message | Meaning | Action |
|---|---|---|
| `PBT_APMSUSPEND` | System is about to suspend. | Mark all power-request handles stale; do not force-release the user's logical session. |
| `PBT_APMRESUMEAUTOMATIC` | Resume after automatic sleep. | Recreate power requests for still-active bindings; tick deadlines. |
| `PBT_APMRESUMESUSPEND` | Resume after user-initiated sleep. | Same as above; treat as a resume, not a new session. |
| `PBT_APMPOWERSTATUSCHANGE` | AC/DC or battery change. | Update diagnostics; optionally warn on battery for long sessions. |
| `WM_WTSSESSION_CHANGE` | Lock/unlock/logon/logoff. | Feed `LockMonitor`; no unlock attempts. |
| `WM_SETTINGCHANGE` (`ImmersiveColorSet`) | Theme changed. | Qt usually emits `colorSchemeChanged`; update DWM title bar. |
| `WM_DPICHANGED` | DPI changed. | Qt handles the window; re-check geometry/tray icon. |

#### 6.2.3 Resume re-acquisition

The Linux inhibitor fd survives suspend because the kernel lock is held across the sleep boundary. A Windows power request does not. The backend must therefore:

1. Keep the logical binding (ID, capabilities, reason) across suspend.
2. On suspend, mark the OS handle stale. Do not call `PowerClearRequest` on a request Windows may already have terminated; just remember that it is no longer valid.
3. On resume, close the stale handle, create a new request object with the same reason, set the same request types, and keep the same binding ID. If recreation fails, emit `bindingLost(id, detail)` so the coordinator can fall back or report failure.
4. Let `Application::onPrepareForSleep(false)` call `m_inhibition.tick(now)` after the backend has re-acquired. If the deadline passed while asleep, the expiry path releases the fresh handle and notifies the user; that is correct and honest.

This also covers the Modern Standby battery case: Windows clears the request silently; the resume handler recreates it. If the machine resumed because the user opened the lid but the session was long, the tick may immediately expire it.

#### 6.2.4 Detecting Modern Standby (diagnostics only)

There is no clean, documented, localized API that says "this machine uses Modern Standby". Options:

- `HKLM\SYSTEM\CurrentControlSet\Control\Power\CsEnabled` (1 = connected standby enabled) is widely used but undocumented.
- `powercfg /a` prints "Standby (S0 Low Power Idle)" but is localized and slow; do not parse it in the app.
- `CallNtPowerInformation(SystemPowerCapabilities)` exposes `AoAc` and battery capabilities, but not a direct Modern Standby flag.

Recommendation: use `CsEnabled` as a **best-effort diagnostics hint only**, label it "detected/unknown", and never gate keep-awake behaviour on it. The five-minute rule is documented; the app can state the caveat unconditionally on battery instead of trying to detect the platform perfectly.

#### 6.2.5 AC/DC state

Use `GetSystemPowerStatus`:

```cpp
SYSTEM_POWER_STATUS s{};
if (GetSystemPowerStatus(&s))
    const bool onAc = (s.ACLineStatus == 1);
```

Show `on battery` in Diagnostics and in the Keep Awake limitation area when a long/indefinite session starts. Do not silently drain a laptop; a one-line warning is enough. Do not change the user's power plan.

---

### 6.3 Session lock detection

`WindowsLockMonitor` uses the same hidden window:

```cpp
WTSRegisterSessionNotification(hwnd, NOTIFY_FOR_THIS_SESSION);
// ...
case WM_WTSSESSION_CHANGE:
    if (wParam == WTS_SESSION_LOCK)   emit lockStateChanged(true);
    if (wParam == WTS_SESSION_UNLOCK) emit lockStateChanged(false);
```

Cleanup with `WTSUnRegisterSessionNotification(hwnd)` before destroying the window. Link `wtsapi32.lib`.

Notes:

- This observes only; it must never unlock or suppress the lock screen.
- `NOTIFY_FOR_THIS_SESSION` is correct for a per-user tray app. Services would use a different path; Kaeru is not a service.
- RDP disconnect/reconnect produces session events; test that the app does not confuse a disconnect with a lock in a way that breaks Keep Awake. In 0.2.0 lock events only feed the deferred Work Log, so the risk is low.
- If registration fails (rare), report `unavailable` in Diagnostics; do not fail the app.

---

### 6.4 Clock model

`BootTimeSource` exists to measure elapsed time **including suspend**, so a countdown can expire while the machine sleeps. On Linux it uses `CLOCK_BOOTTIME`; on Windows the closest documented equivalent is `QueryInterruptTime`, whose interrupt-time count includes sleep and hibernation **[docs]**. `QueryUnbiasedInterruptTime` explicitly excludes sleep, so it is the wrong choice.

```cpp
// Constructor: capture origin
ULONGLONG origin = 0;
QueryInterruptTime(&origin); // 100 ns units, includes sleep

// nowMs()
ULONGLONG now = 0;
QueryInterruptTime(&now);
return qint64((now - origin) / 10000); // 100 ns -> ms
```

Fallback: `GetTickCount64()` (milliseconds since boot; it also advances across sleep for practical purposes). `BootTimeSource::available()` should return `true` on Windows 10+ for either path; the honest fallback is only needed for very old systems, which are out of scope.

Practical notes:

- `QueryInterruptTime` is available on Windows 10 1607+; Windows 10 22H2 and Windows 11 are fine. Include `<windows.h>`; if the declaration is missing under an old SDK, include `<realtimeapiset.h>`.
- Fast Startup can preserve the kernel session across a "shutdown"; the tick count may not reset exactly at the user's perceived boot. It still measures elapsed time including sleep, which is what the timer needs. Do not use it as a wall-clock or boot-history source.
- Deadlines remain wall-clock based (`QDateTime`), as in 0.2.0. A user changing the system clock can move a deadline; the existing timer engine and tests define the behaviour. Do not switch deadlines to boot time without re-reading ADR-003.
- Add a Windows branch to `test_clocks`: `BootTimeSource::available()` is true, `nowMs()` is non-decreasing, and a fake clock still drives deterministic tests. A real suspend test is manual, not a unit test.

---

### 6.5 Single instance and IPC

#### 6.5.1 Single instance

D-Bus name ownership is replaced by a **session-local named mutex**:

```cpp
HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Kaeru.SingleInstance");
const bool primary = mutex && GetLastError() != ERROR_ALREADY_EXISTS;
```

- No `Global\` prefix: the mutex is per-session, which is what a tray app wants. Two users logged into different sessions each get their own Kaeru.
- The kernel releases the mutex when the process exits, including a crash. There is no stale lock file to clean up.
- Keep the handle for the process lifetime; close it on exit.
- Use the same name for Inno Setup's `AppMutex=Kaeru.SingleInstance` so the installer can detect a running instance.

#### 6.5.2 Local control server

The primary instance creates a `QLocalServer`:

```cpp
m_server = new QLocalServer(this);
m_server->setSocketOptions(QLocalServer::UserAccessOption); // same-user only
m_server->listen(QStringLiteral("Kaeru.Control.%1").arg(sessionId));
```

- `UserAccessOption` restricts the named pipe to the current user. This is important: `QLocalServer` names are not a security boundary by default.
- Include the Windows session ID in the name (for example `Kaeru.Control.2`) so different logged-in users do not collide. Obtain it with `ProcessIdToSessionId(GetCurrentProcessId(), &sid)`.
- One request per connection is enough: the client writes one JSON line, the server writes one JSON line, both close. This keeps the protocol trivial and avoids framing bugs.
- Cap the request at 64 KiB; reject oversized payloads before parsing.
- Use `QJsonDocument` and validate the schema. Never pass the payload to a shell.
- The server dispatches to `CliParser` + `CommandRouter`; it does not expose arbitrary methods.

Wire format:

```json
{"version":1,"args":["status","--json"]}
```

```json
{"version":1,"exitCode":0,"stdout":"{...}","stderr":""}
```

Errors use a non-zero `exitCode` and a short `stderr`; a malformed request gets exit code 2.

#### 6.5.3 Secondary instance

A second GUI launch:

1. Fails to create the mutex (`ERROR_ALREADY_EXISTS`).
2. Connects to the local server and sends `{"version":1,"args":["open"]}`.
3. Exits 0.
4. If the server is not ready yet (startup race), retry for ~2–3 seconds with a short delay. If it still fails, show a message box: "Kaeru is already running but is not responding." Do not start a second tray icon.

`--background` as a second launch should probably **not** pop the window; treat it as a no-op forward. The current Linux code always calls `activateExisting()` (which shows the window) regardless of `--background`. Decide and document; the recommended behaviour is: plain `kaeru` shows the window, `kaeru --background` exits silently if already running.

#### 6.5.4 Security notes

- Same-user pipe access, fixed command set, size limit, no shell.
- Do not accept file paths or command lines from the socket for execution. `export` is deferred; if re-enabled, validate the destination path and keep it inside the user's chosen directory.
- The mutex name is not a secret; it is only a rendezvous point. The pipe ACL is the security control.
- Do not run Kaeru elevated. An elevated tray app writes to a different HKCU context and confuses autostart; document "do not run as administrator".

---

### 6.6 CLI and console behaviour

#### 6.6.1 Recommendation: two binaries

| Approach | Pros | Cons | Verdict |
|---|---|---|---|
| **`kaeru.exe` (GUI) + `kaeru-cli.exe` (console)** | Reliable stdout/stderr and exit codes in cmd/PowerShell; no console flash; clean separation; easy to test. | Two binaries; docs must say `kaeru-cli`. | **Recommended.** |
| Single GUI binary + `AttachConsole(ATTACH_PARENT_PROCESS)` | One binary; `kaeru status` preserves the Linux muscle memory. | cmd does not wait for GUI apps, so output can race the prompt and exit codes may be lost; needs `freopen`/UTF-8 plumbing; fragile in Windows Terminal. | Acceptable only if a single binary is a hard requirement. |
| Single console binary that hides its console for GUI mode | One binary; output works. | Console window flashes on Explorer launch unless launched via a shim; ugly for a tray app. | Do not use. |

The GUI binary should be `WIN32_EXECUTABLE TRUE`; the CLI binary should be a normal console executable. Both link the same `kaeru_app`/`kaeru_core` libraries. The CLI does **not** create a `QApplication`; it uses `QCoreApplication` and the local socket.

#### 6.6.2 Commands and exit codes

Preserve 0.2.0 semantics:

| Command | Behaviour | Exit code |
|---|---|---|
| `kaeru-cli status [--json]` | Query the running app. | 0 ok; 3 not running; 4 failed. |
| `kaeru-cli diagnostics [--json]` | Query backend/capability details. | 0 / 3 / 4. |
| `kaeru-cli awake on --duration 30m --mode system\|display\|both` | Start/replace a timed session. | 0; 2 usage; 3 not running; 4 failed; 5 denied. |
| `kaeru-cli awake indefinite` | Start an indefinite session. | same. |
| `kaeru-cli awake off` | Stop and suppress automatic reactivation. | same. |
| `kaeru-cli open` | Show the running window. | 0; 3 not running. |
| `kaeru-cli quit` | Quit the running app. | 0; 3 not running. |
| `--help`, `--version` | Local; do not require a running instance. | 0. |

#### 6.6.3 Console details

- Call `SetConsoleOutputCP(CP_UTF8)` and `SetConsoleCP(CP_UTF8)`; write UTF-8. The app's strings include `—`, `…`, and `·`; avoid mojibake.
- Flush stdout/stderr before returning.
- Do not print to a console from the GUI process. If the GUI is launched with CLI args, forward them and exit; do not try to print.
- Install both binaries in `{app}`. Add an optional "Add Kaeru CLI to PATH" installer task (off by default). Document the full path in `README-Windows.md`.
- A `kaeru.cmd` shim is optional; do not create one that shadows the GUI exe.

### 6.7 Autostart

#### 6.7.1 Mechanism

Use the per-user Run key; no admin, no service, no scheduled task:

```
HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run
    Kaeru = "C:\Users\<user>\AppData\Local\Programs\Kaeru\kaeru.exe" --background
```

- Quote the executable path. An unquoted path with spaces is a classic hijack vector.
- Use `QSettings` with `QSettings::NativeFormat` or `RegSetValueExW`; either is fine. Keep the value name stable (`Kaeru`).
- `--background` starts hidden; `--awake-on-login` is optional and should remain an explicit user choice.
- Windows 11 exposes the entry in **Settings > Apps > Startup** and **Task Manager > Startup apps**. That is desirable: the user can disable it without editing the registry.

#### 6.7.2 Enable/disable semantics

`isEnabled()` must answer two questions:

1. Does the Run value exist?
2. Does it point at **this** executable with the expected arguments?
3. Has Windows disabled it via `StartupApproved`?

If the path is stale (app moved or upgraded), report "stale entry" and offer repair. Do not silently rewrite the registry on every launch; rewrite only when the user enables autostart or explicitly repairs it.

`enable()` writes the quoted current path and clears any stale `StartupApproved` override. `disable()` removes both the Run value and Kaeru's `StartupApproved` value (best-effort), so a later enable is not blocked by an old disabled state.

#### 6.7.3 The `StartupApproved` caveat

Windows stores a separate enabled/disabled state here:

```
HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run
    Kaeru = <binary blob>
```

Common first-byte values are `0x02`/`0x06` (enabled) and `0x03`/`0x07` (disabled); the rest is a timestamp/opaque data. This format is undocumented. Treat it as **best-effort diagnostics**:

- If the Run value exists but the first byte's low bit is set, show "Disabled in Windows startup settings" and do not claim autostart is active.
- Offer a "Repair startup" action that deletes Kaeru's `StartupApproved` value and rewrites the Run value. Tell the user this clears a Windows-level disable.
- Never fight the user: if they disabled Kaeru in Task Manager, respect it and explain how to re-enable it.

#### 6.7.4 Installer interaction

Do **not** add a second autostart mechanism in the installer. The app's Settings page should be the single source of truth. The installer may offer a "Start Kaeru when I sign in" checkbox that writes the same Run value, but then the app must read it back and reflect it. For v1, omit the installer checkbox and document the Settings toggle.

On upgrade, the installer rewrites the Run value if it exists, so a moved install directory does not break autostart. On uninstall, remove the Run value (the app is gone); preserve settings/data by default.

---

### 6.8 Notifications

#### 6.8.1 Two tiers

| Tier | Mechanism | When it works | Limitations |
|---|---|---|---|
| **Baseline** | `QSystemTrayIcon::showMessage(title, body, icon, msecs)` → `Shell_NotifyIcon(NIF_INFO)` | Works without an installer or AUMID; appears as a toast-style notification on Windows 10/11. | Timeout is system-controlled; may not persist in Action Center; attributed to the tray icon/app; sound follows system settings. |
| **Native toast** | WinRT `ToastNotificationManager` with an AppUserModelID and a Start Menu shortcut | Full Windows toast, Action Center history, per-app notification settings, audio. | Requires AUMID + shortcut; more code; no click action unless a COM activator is registered. |

Recommendation: implement the baseline first (it is a few lines and always works with the tray), then add native toasts for the release build. If the toast API or shortcut is unavailable (portable ZIP, policy), fall back to the balloon. Never let a missing toast make the expiry silent.

#### 6.8.2 Native toast requirements

- Set the process AUMID **early**, before any window:
  ```cpp
  SetCurrentProcessExplicitAppUserModelID(L"io.github.kaeru.Kaeru");
  ```
- The Start Menu shortcut created by the installer must carry the same AUMID:
  ```ini
  [Icons]
  Name: "{autoprograms}\Kaeru"; Filename: "{app}\kaeru.exe"; \
        AppUserModelID: "io.github.kaeru.Kaeru"
  ```
- Microsoft: without a valid Start Menu/All Programs shortcut, a desktop app cannot raise a toast **[docs]**.
- Build the XML with `ToastNotificationManager::GetTemplateContent(ToastText02)` and set the two text nodes; add `<audio src="ms-winsoundevent:Notification.Default"/>` only when the user enabled sound.
- Check `ToastNotifier.Setting()`:
  - `Enabled` → show.
  - `DisabledForApplication` / `DisabledForUser` / `DisabledByGroupPolicy` → fall back to the balloon (if possible) and report the state in Diagnostics.
- Do not change Windows Focus Assist / Do Not Disturb. If the system suppresses the notification, that is the user's choice.

#### 6.8.3 Click behaviour and scope

For v1, notifications are informational (expiry, resume caveat). A click can simply dismiss. Click-to-open would require `AppUserModelToastActivatorCLSID`, a COM server, and registration; that is post-1.0. The tray menu already provides Open/Settings/Quit.

#### 6.8.4 Portable ZIP

No installer → no Start Menu shortcut → native toast may not work. Use the tray balloon and document: "For full notifications, use the installer; the portable build falls back to tray balloons." Do not create a shortcut silently on first run.

#### 6.8.5 Notification inventory for 0.2.0

- Keep Awake expired ("Your Keep Awake time has ended. The computer may sleep again.").
- Optional: resumed after sleep and the request had to be re-acquired (only if the user enabled notifications; avoid noise).
- No notification for every state change; the tray and window already show status.

---

### 6.9 Theme, DPI, and native integration

#### 6.9.1 Colour scheme

Qt 6.5+ exposes `QStyleHints::colorScheme()` and `colorSchemeChanged(Qt::ColorScheme)` **[docs]**. On Windows, Qt reads `AppsUseLightTheme` and listens for `WM_SETTINGCHANGE`/`ImmersiveColorSet`. Use it instead of the XDG portal watcher:

```cpp
connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
        this, [this](Qt::ColorScheme) { applyTheme(); });
```

Keep the existing Fusion style + custom palette/QSS for Kaeru's identity. Fusion is consistent across Windows 10/11 and avoids the Qt 6.7+ `windows11` style changing widget metrics. Evaluate `windows11` later as a polish option, not a port requirement.

#### 6.9.2 Dark title bar

Fusion/QSS does not colour the native title bar. Use DWM:

```cpp
BOOL dark = isDark ? TRUE : FALSE;
DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */,
                      &dark, sizeof(dark));
```

- Attribute 20 is current; on Windows 10 1809–1903, attribute 19 was used. Try 20, then 19 as a fallback.
- Call after the window handle exists and again on theme change.
- Windows 11 may also accept `DWMWA_CAPTION_COLOR` (35) for a custom caption colour; optional.
- Link `dwmapi.lib`.

#### 6.9.3 High contrast and accessibility

Qt's `colorScheme()` returns `Unknown` for high-contrast mode. The current `Theme::apply` treats `Unknown` as light, which would override the user's high-contrast palette with Kaeru's light theme. Add a Windows guard:

```cpp
HIGHCONTRASTW hc{ sizeof(hc) };
if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)
    && (hc.dwFlags & HCF_HIGHCONTRASTON)) {
    // Do not apply the custom palette/QSS; use the system style and colours.
}
```

Test with a high-contrast theme; keyboard navigation and focus rectangles must remain visible.

#### 6.9.4 Fonts and DPI

- Windows uses Segoe UI 9 pt by default; the QSS sets `font-size: 13px`. At 100 % this is close; at 125/150/200 % Qt scales logical pixels. Visual QA is required for clipped labels, the timer, and the tray menu.
- Qt 6 is per-monitor DPI aware. Add a `PerMonitorV2` manifest entry and test mixed-DPI multi-monitor setups.
- Window geometry is stored in logical coordinates; restoring on a different monitor/DPI can place the window off-screen. `WindowGeometry.h` already guards, but test it on Windows.
- The tray icon uses the PNG set (16–256). Windows picks the appropriate size; no SVG runtime dependency is needed.

#### 6.9.5 Native look checklist

- `.ico` for the exe, installer, Start Menu, and toast.
- Window icon set via `QApplication::setWindowIcon` / `MainWindow`.
- Taskbar grouping uses the AUMID; set it before window creation.
- Standard minimize/maximize/close; close hides to tray when a tray exists.
- No custom frame; keep the native title bar for Snap Layouts, accessibility, and dark-mode support.
- Alt+F4 hides (when tray available); Quit is explicit.

---

### 6.10 Tray behaviour on Windows

#### 6.10.1 What Qt gives you

`QSystemTrayIcon` on Windows uses `Shell_NotifyIcon` and a hidden tray message window. Qt handles `TaskbarCreated` after an Explorer restart, re-adds the icon, and provides `Trigger`/`Context`/`DoubleClick` activation reasons **[docs/source]**. This is a good baseline; no custom `Shell_NotifyIcon` code is needed.

#### 6.10.2 Windows 11 overflow

Windows 11 hides new notification-area icons in the overflow flyout by default. The app cannot force the icon onto the taskbar. Mitigations:

- On first run, show a one-time balloon/toast: "Kaeru is running in the notification area. If you don't see the frog, click the ^ arrow or enable Kaeru in Taskbar settings."
- Add a short note to Settings/Diagnostics and `docs/windows.md`.
- Do not repeatedly nag. A "Show me how" button can open `ms-settings:taskbar` (optional).
- Test after an Explorer restart; the icon should return to its previous slot/overflow state.

#### 6.10.3 Menu text

QMenu does not render HTML in `QAction` text. Force the plain path on Windows:

```
Kaeru: ON — 1h 24m remaining
Kaeru: OFF — Inactive
```

Keep the green/red status dot icon. Put the longer limitation/error text in the tray tooltip and the main window; Windows tooltips are limited to 128 characters, so truncate gracefully.

#### 6.10.4 Click behaviour

The current Linux design: left-click toggles Keep Awake; right-click opens the menu. On Windows, users often expect left-click to open the window. Options:

| Behaviour | Pros | Cons |
|---|---|---|
| **Keep left-click = toggle** | Consistent with Kaeru's identity; fast. | Surprises Windows users; double-click can toggle twice. |
| Left-click = open; menu item toggles | Familiar Windows convention. | Loses the one-click toggle. |
| Single-click toggles; double-click opens (debounced) | Both available. | Needs a ~250 ms debounce; slightly complex. |

Recommendation for v1: **keep left-click = toggle** (documented in the tooltip and README), and add a 250 ms debounce so a double-click does not toggle twice. Revisit after usability testing. Do not ship a hidden behaviour change without documentation.

#### 6.10.5 Fallback

If `QSystemTrayIcon::isSystemTrayAvailable()` is false (rare on Windows; Explorer may be restarting), keep the existing visible fallback window with status/toggle controls. Do not quit silently.

---

### 6.11 Paths, settings, storage, and permissions

#### 6.11.1 Recommended layout

| Purpose | Linux 0.2.0 | Windows target |
|---|---|---|
| Settings | `$XDG_CONFIG_HOME/kaeru/kaeru.conf` | `%APPDATA%\Kaeru\kaeru.ini` |
| Database | `$XDG_DATA_HOME/kaeru/kaeru.db` | `%LOCALAPPDATA%\Kaeru\kaeru.db` |
| Cache | `$XDG_CACHE_HOME/kaeru` | `%LOCALAPPDATA%\Kaeru\cache` |
| Runtime IPC | `$XDG_RUNTIME_DIR` (not used by DBus backend) | Named pipe; no directory |
| Logs (new) | stderr / journal | `%LOCALAPPDATA%\Kaeru\logs\kaeru.log` (rotating) |
| Test sandbox | `KAERU_TEST_HOME` | `KAERU_TEST_HOME` (same mechanism) |

Use `QStandardPaths::AppDataLocation` for Roaming settings and `AppLocalDataLocation` for local data, or construct the paths from `%APPDATA%`/`%LOCALAPPDATA%` explicitly. Keep `QSettings::IniFormat`; it is portable, readable, and easy to back up. Do not move settings into the registry for v1.

#### 6.11.2 Permissions

`QFile::setPermissions(ReadOwner|WriteOwner)` is a POSIX `0600` idiom. On Windows it does not create that ACL; it may only toggle read-only. Guard it:

```cpp
#ifndef Q_OS_WIN
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
#endif
```

The per-user profile directories are already restricted to the user by inherited ACLs. For v1, do not hand-roll a DACL; if hardening is required later, use `SetSecurityInfo` with the current user SID and test on domain/roaming profiles.

#### 6.11.3 Roaming profiles

If settings live under `%APPDATA%`, a domain roaming profile may sync them. That is usually desirable for a small INI. The database stays in `%LOCALAPPDATA%` and does not roam. Document this; do not put the SQLite database in Roaming.

#### 6.11.4 Logging

Add a small rotating log (`QInstallMessageHandler`) for support:

- Default: warnings/errors only, capped at ~1 MB × 3 files.
- `--debug` or an env var (`KAERU_DEBUG=1`) enables verbose logs.
- Never log the user's window titles, file paths outside Kaeru's data, or input activity.
- No telemetry, no upload. The log is local and user-shareable.

#### 6.11.5 Work Log data

Work Log remains deferred; the database is not opened. Keep the schema/migrations portable. If re-enabled later, the Windows path is already defined and per-user. Backups/CSV export must use native path separators only at the UI boundary.

---

### 6.12 Update checker

The existing `UpdateChecker` calls `https://api.github.com/repos/Emne-Eiji/kaeru/releases/latest` with a User-Agent and GitHub API version header. On Windows:

- Filter the release assets for the Windows installer/portable ZIP. If the latest release is Linux-only, say "No Windows build is published for this release" instead of linking a `.deb`.
- Compare the installed version against the Windows asset's release tag/version. If Linux and Windows use different tag schemes, add a platform-specific channel (for example a `windows-latest` tag or asset naming convention).
- Do not auto-download or auto-install. Open the release page in the default browser.
- Handle rate limits (60 requests/hour unauthenticated per IP) and network errors with a clear message; never block the UI.
- Qt 6 on Windows uses Schannel for TLS; no OpenSSL DLL is required. Do not bundle OpenSSL unless a Qt build demands it.

### 6.13 Windows resources, manifest, icon, and version info

#### 6.13.1 `.ico`

Generate a multi-resolution `kaeru.ico` from the existing frog PNGs: 16, 24, 32, 48, 64, 128, 256. ICO entries at 256 can be PNG-compressed. Commit the `.ico`; do not require ImageMagick at build time. Use it for:

- the executable icon (`.rc`);
- the installer (`SetupIconFile`);
- the Start Menu shortcut (inherits the exe icon);
- Add/Remove Programs (`UninstallDisplayIcon`);
- toast branding (via the shortcut/AUMID).

#### 6.13.2 `.rc`

```rc
IDI_ICON1 ICON "kaeru.ico"

1 VERSIONINFO
FILEVERSION     0,3,0,0
PRODUCTVERSION  0,3,0,0
FILEOS          VOS_NT_WINDOWS32
FILETYPE        VFT_APP
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904B0"
    BEGIN
      VALUE "CompanyName",      "Emne-Eiji"
      VALUE "FileDescription",  "Kaeru - dependable keep awake utility"
      VALUE "FileVersion",      "0.3.0.0"
      VALUE "InternalName",     "kaeru"
      VALUE "LegalCopyright",   "GPL-3.0-or-later"
      VALUE "OriginalFilename", "kaeru.exe"
      VALUE "ProductName",      "Kaeru"
      VALUE "ProductVersion",   "0.3.0"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
```

Generate the numeric version from CMake so it cannot drift from `PROJECT_VERSION`.

#### 6.13.3 Manifest

```xml
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3">
    <security>
      <requestedPrivileges>
        <requestedExecutionLevel level="asInvoker" uiAccess="false"/>
      </requestedPrivileges>
    </security>
  </trustInfo>
  <application xmlns="urn:schemas-microsoft-com:asm.v3">
    <windowsSettings>
      <dpiAware xmlns="http://schemas.microsoft.com/SMI/2005/WindowsSettings">true/pm</dpiAware>
      <dpiAwareness xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">PerMonitorV2</dpiAwareness>
      <longPathAware xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">true</longPathAware>
    </windowsSettings>
  </application>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1">
    <application>
      <!-- Windows 10 and Windows 11 -->
      <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/>
    </application>
  </compatibility>
</assembly>
```

`asInvoker` is essential: no UAC prompt, no admin. Validate that Qt/CMake is not already embedding a conflicting manifest; if both exist, the resource compiler/linker will complain or produce two manifests. Test with `mt.exe -inputresource:kaeru.exe;#1 -out:extracted.manifest`.

#### 6.13.4 AUMID and version metadata

- Call `SetCurrentProcessExplicitAppUserModelID(L"io.github.kaeru.Kaeru")` at the start of GUI `main`.
- Set `QCoreApplication::setApplicationVersion(KAERU_VERSION)` and use the same value in the About page, `.rc`, and installer.
- Keep `KAERU_APP_ID` as the single source of truth for the AUMID; add a compile-time check that it is non-empty and has no spaces.

### 6.14 Diagnostics and honest status

The Windows Diagnostics page should show, at minimum:

- Backend: `windows-power-request`; API available; last `PowerSetRequest` result.
- Effective capabilities: `system-sleep`, `session-idle`; requested vs effective.
- Limitation text: Modern Standby battery, user-initiated sleep, display-only semantics.
- Power source: AC/battery; battery percentage if available.
- Suspend/resume registration: available/unavailable; last event.
- Lock detection: available/unavailable; last event.
- Notifications: toast/balloon/fallback; AUMID/shortcut present; system setting.
- Autostart: Run value, target path, `StartupApproved` state.
- Theme: light/dark/unknown; high contrast; DWM result.
- IPC: server name, listening; last client result.
- Build: version, Qt version, Windows build number, architecture.

The CLI `status --json` should include the same backend/limitation fields so scripts can make honest decisions. Never report `active` solely because the user clicked a button.

---

## 7. Build system changes

### 7.1 CMake structure

```cmake
cmake_minimum_required(VERSION 3.22)   # raise to the chosen Qt's minimum
project(kaeru VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network Sql Test)
if(UNIX AND NOT APPLE)
  find_package(Qt6 REQUIRED COMPONENTS DBus)
endif()

if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8 /Zc:__cplusplus)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ... core/storage/app/ui targets as today ...

if(WIN32)
  target_sources(kaeru_platform PRIVATE
    src/platform/windows/WindowsInhibitBackend.cpp
    src/platform/windows/WindowsPowerMonitor.cpp
    src/platform/windows/WindowsLockMonitor.cpp
    src/platform/windows/WindowsMessageWindow.cpp
    src/platform/windows/WindowsAutostartBackend.cpp
    src/platform/windows/WindowsNotifications.cpp
    src/platform/windows/WindowsSingleInstance.cpp
    src/platform/windows/WindowsThemeWatcher.cpp
    src/platform/windows/LocalControlServer.cpp
  )
  target_link_libraries(kaeru_platform PRIVATE wtsapi32 dwmapi)
  target_compile_definitions(kaeru_platform PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
else()
  target_sources(kaeru_platform PRIVATE
    src/platform/linux/PortalInhibitBackend.cpp
    # ... existing Linux adapters ...
  )
  target_link_libraries(kaeru_platform PUBLIC Qt6::DBus)
endif()
```

The exact source list should be split by platform rather than compiled with `#ifdef` inside each file. Move the Linux files to `src/platform/linux/` and add `src/platform/windows/`; keep a small `Platform.h` factory so `Application.cpp` has no `#ifdef Q_OS_WIN`.

### 7.2 Executables and resources

```cmake
if(WIN32)
  add_executable(kaeru WIN32 src/app/main_gui.cpp ${KAERU_WIN_RESOURCES})
  add_executable(kaeru-cli src/app/main_cli.cpp)
  set_target_properties(kaeru PROPERTIES WIN32_EXECUTABLE TRUE)
  target_sources(kaeru PRIVATE resources/windows/kaeru.rc)
else()
  add_executable(kaeru src/app/main.cpp)
endif()
```

- `main_gui.cpp` and `main_cli.cpp` should be thin wrappers around shared `runGui()`/`runCli()` functions, so startup logic is not duplicated.
- Add the `.rc` only to the GUI target (and optionally the CLI for version info; the CLI does not need an icon).
- Use `configure_file` to generate `kaeru_version.h` from `PROJECT_VERSION` and the `.rc` version numbers.

### 7.3 Deployment

Use Qt's deploy script (Qt 6.3+) or `windeployqt`:

```cmake
qt_generate_deploy_app_script(
  TARGET kaeru
  OUTPUT_SCRIPT deploy_script
  NO_UNSUPPORTED_PLATFORM_ERROR)
install(SCRIPT ${deploy_script})
```

or, for a manual staging directory:

```powershell
windeployqt --release --compiler-runtime --dir dist build\kaeru.exe
windeployqt --release --compiler-runtime --dir dist build\kaeru-cli.exe
```

Check that the deployed tree contains:

```
kaeru.exe
kaeru-cli.exe
Qt6Core.dll, Qt6Gui.dll, Qt6Widgets.dll, Qt6Network.dll, Qt6Sql.dll
platforms\qwindows.dll
styles\qmodernwindowsstyle.dll   (or the style plugin for your Qt build)
imageformats\qico.dll, qpng.dll, ...
sqldrivers\qsqlite.dll           (future Work Log; still deploy)
tls\qschannelbackend.dll         (Qt 6 Schannel)
vc_redist runtime DLLs           (if --compiler-runtime)
```

`windeployqt` can miss plugins that are loaded dynamically. Smoke-test on a **clean** Windows VM with no Qt/MSVC installed; that is the only reliable check.

### 7.4 Dependencies and toolchain

| Dependency | Version | Notes |
|---|---|---|
| Visual Studio 2022 | 17.10+ | MSVC x64; `/utf-8`, `/W4`; Windows SDK 10.0.22621+. |
| CMake | 3.22+ | Match the chosen Qt's minimum; Ninja generator recommended. |
| Qt | 6.12.x (or newer if Win10 dropped) | Qt 6.5+ needed for `QStyleHints::colorScheme`. |
| Inno Setup | 6.3+ | `x64compatible`; `AppUserModelID`; per-user install. |
| Windows SDK libs | — | `wtsapi32`, `dwmapi`, `shell32`, `advapi32`, `user32`, `kernel32`. |
| C++/WinRT | NuGet/headers | Only if native toasts are implemented with WinRT. |
| Signing | — | `signtool` + OV/EV cert or OSS signing service. |

### 7.5 Build commands

```powershell
# Configure
cmake -S . -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=C:\Qt\6.12.0\msvc2022_64

# Build
cmake --build build --config Release

# Test
ctest --test-dir build --output-on-failure

# Stage
cmake --install build --prefix dist
# or run windeployqt on the built exes
```

Add a `CMakePresets.json` with `windows-msvc-release` and `windows-msvc-debug` presets so contributors do not hand-edit paths.

### 7.6 CI

Add `.github/workflows/windows.yml`:

- `windows-2022` runner.
- `jurplel/install-qt-action` (or `aqtinstall`) with Qt 6.12.x MSVC 2022 x64.
- Configure/build with Ninja; run `ctest`.
- `windeployqt` into `dist`; zip the portable build.
- Install Inno Setup (Chocolatey) and compile the installer.
- Upload artifacts; optionally sign in a protected job with secrets.
- Cache Qt and CMake to keep runs fast.

Remember: GitHub-hosted Windows runners are **Windows Server**, not Windows 11. They prove the build and unit tests, not tray/Modern Standby behaviour. Manual VM/hardware testing remains mandatory.

## 8. Packaging and distribution

### 8.1 Options

| Option | Fit for Kaeru | Effort | Signing | Autostart | Verdict |
|---|---|---|---|---|---|
| **Inno Setup, per-user** | Excellent for a small Qt tray utility; installs to `%LOCALAPPDATA%\Programs\Kaeru`; no admin; Start Menu shortcut for AUMID/toasts. | Low–medium | Sign setup + uninstaller | HKCU Run works normally | **Recommended.** |
| Portable ZIP | Excellent companion; no install; users can try it; no shortcut → toast fallback. | Low | Optional (sign the exe) | Run key works, but path may move | **Recommended companion.** |
| WiX/MSI | Good for enterprise deployment/GPO; per-machine or per-user; more authoring. | Medium–high | Sign MSI + exe | HKCU Run works | Optional, on request. |
| MSIX / Microsoft Store | Sandboxed identity, Store signing, clean updates. | High | Store or certificate | `StartupTask` instead of Run key; redesign needed | **Not in v1.** |
| Chocolatey/Scoop | Nice for developer audiences; wraps the installer/ZIP. | Low | Inherits installer | Same | Optional after winget. |
| **winget** | The default Windows package manager; high visibility. | Low | Manifest references signed installer | Same | **Recommended after first stable release.** |

### 8.2 Recommended release shape

Ship three artifacts:

1. `kaeru-0.3.0-windows-x64-setup.exe` — signed per-user Inno installer.
2. `kaeru-0.3.0-windows-x64-portable.zip` — signed binaries + Qt DLLs/plugins; no installer.
3. `SHA256SUMS.txt` — checksums for both; optionally a `.sig`/signature verification instructions.

Plus a source tag (`v0.3.0`) and a winget manifest PR after the release is stable.

### 8.3 Inno Setup specification

```ini
[Setup]
AppId={{YOUR-STABLE-GUID}}
AppName=Kaeru
AppVersion=0.3.0
AppPublisher=Emne-Eiji
AppPublisherURL=https://github.com/Emne-Eiji/kaeru
AppSupportURL=https://github.com/Emne-Eiji/kaeru/issues
DefaultDirName={localappdata}\Programs\Kaeru
DefaultGroupName=Kaeru
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=kaeru-0.3.0-windows-x64-setup
SetupIconFile=kaeru.ico
UninstallDisplayIcon={app}\kaeru.exe
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
AppMutex=Kaeru.SingleInstance
CloseApplications=yes
RestartApplications=no
SignedUninstaller=yes

[Icons]
Name: "{autoprograms}\Kaeru"; Filename: "{app}\kaeru.exe"; \
      AppUserModelID: "io.github.kaeru.Kaeru"
Name: "{autodesktop}\Kaeru"; Filename: "{app}\kaeru.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked

[Files]
Source: "dist\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs
Source: "LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
```

Key decisions:

- **Per-user only** (`PrivilegesRequired=lowest`). No UAC, no `Program Files`, no machine-wide state.
- **Stable AppId GUID** across versions so upgrades work.
- **Start Menu shortcut with AUMID** for toasts. Do not skip it.
- **AppMutex** matches the app's named mutex; the installer can detect a running Kaeru.
- **No autostart checkbox**; the app Settings page is the single source of truth.
- **Preserve user data** on uninstall by default. Add an optional "Remove my Kaeru settings and data" task/checkbox that deletes `%APPDATA%\Kaeru` and `%LOCALAPPDATA%\Kaeru` only after confirmation.
- **Signed uninstaller**: Inno can sign the generated uninstaller if `SignTool` is configured.
- **x64 only** for v1. `x64compatible` requires Inno 6.3+; use `x64` on older Inno.
- **CloseApplications**: Inno's Restart Manager integration may not detect a Qt tray app; `AppMutex` is the reliable prompt. Document "quit Kaeru before upgrading" if needed.
- **Upgrade**: same AppId, higher version; install over the old directory; preserve data. Test both in-place upgrade and uninstall/reinstall.

### 8.4 Portable ZIP

Contents:

```
kaeru.exe
kaeru-cli.exe
Qt6*.dll
platforms\qwindows.dll
styles\...
imageformats\...
sqldrivers\qsqlite.dll
tls\qschannelbackend.dll
LICENSE
THIRD_PARTY_NOTICES.md
README-Windows.txt
```

- No installer, no registry writes except the optional autostart Run value when the user enables it.
- Native toasts may not work without a Start Menu shortcut; the tray balloon is the fallback.
- Document that settings still live in `%APPDATA%\Kaeru`; a true portable mode (settings next to the exe) is post-1.0.
- Sign `kaeru.exe`/`kaeru-cli.exe` even in the ZIP; checksum the ZIP.

### 8.5 Code signing and SmartScreen

This is the main external dependency for a frictionless release.

| Option | Reputation | Cost/lead time | Notes |
|---|---|---|---|
| **EV Authenticode** | Immediate SmartScreen reputation (certificate-bound). | High cost; hardware token/HSM; identity validation. | Best UX; overkill for a small OSS utility unless sponsored. |
| **OV Authenticode** | Reputation builds with downloads; initial warnings possible. | Moderate cost; identity validation; hardware token/HSM. | Common choice for indie software. |
| **SignPath Foundation / OSS signing** | Depends on the service; often recognized. | Free/application-based for eligible OSS. | Good fit for Kaeru if accepted; verify current eligibility. |
| **Azure Trusted Signing** | Microsoft-managed; reputation. | Subscription; organization eligibility (history/verification). | Check whether an individual/small OSS project qualifies. |
| **Unsigned** | SmartScreen warning; browser warnings; AV heuristics. | Free. | Acceptable only for a clearly labelled preview with checksums. |

Signing steps:

```powershell
signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 `
  /a kaeru.exe kaeru-cli.exe
# Build the installer, then sign it (and configure Inno to sign the uninstaller)
signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 `
  /a kaeru-0.3.0-windows-x64-setup.exe
signtool verify /pa /v kaeru-0.3.0-windows-x64-setup.exe
```

- Sign **before** computing checksums; publish checksums of the signed artifacts.
- Timestamp with an RFC3161 URL; without a timestamp, signatures expire with the certificate.
- Signing does not guarantee zero antivirus false positives. If Defender flags the build, submit it to Microsoft's false-positive portal and document the result.
- Never ship a self-signed certificate as "signed" for public downloads; it does not help SmartScreen.

### 8.6 winget and other package managers

After the first stable signed release:

- Submit `Emne-Eiji.Kaeru` to `microsoft/winget-pkgs`.
- Manifest: `InstallerType: inno`, `Scope: user`, `InstallModes: interactive/silent`, `UpgradeBehavior: install`, `InstallerUrl` to the GitHub release asset, `InstallerSha256`.
- Silent switches: `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART`.
- Validate with `winget validate` and install in a clean VM.
- Update the manifest each release (or automate with `wingetcreate`).
- Chocolatey/Scoop are optional; do not duplicate effort until winget is stable.

### 8.7 Release artifacts and checksums

| Artifact | Purpose |
|---|---|
| `kaeru-<version>-windows-x64-setup.exe` | Primary install; signed; per-user. |
| `kaeru-<version>-windows-x64-portable.zip` | No-install trial/portable use. |
| `SHA256SUMS.txt` | Integrity; include both artifacts. |
| `kaeru-<version>-windows-x64-symbols.zip` | PDBs for crash analysis; optional, separate. |
| Source tag `v<version>` | GPL source compliance; reproducible build reference. |
| `docs/windows-validation.md` | Evidence for the release. |
| winget manifest | Post-release distribution. |

Naming should include version, OS, architecture, and packaging type. Avoid spaces in asset names; GitHub handles them poorly in scripts.

### 8.8 Licensing compliance

- Kaeru is **GPL-3.0-or-later**. Distributing Windows binaries requires the corresponding source (the public tag is sufficient) and the license text.
- Qt 6 open-source is **LGPLv3/GPLv3**. Dynamic linking to Qt DLLs is the simplest compliant path for a GPLv3 app; include Qt's license notices and a written offer/URL for the Qt source used.
- Do not statically link Qt unless you have verified GPL/LGPL obligations and can provide relinking materials. Dynamic DLLs are safer and already required by `windeployqt`.
- Include `LICENSE`, `THIRD_PARTY_NOTICES.md` (Qt, C++/WinRT, Inno Setup if applicable), and the frog artwork license/attribution.
- The About page should link to the source repository and license.
- If you add a code-signing service or installer, check its license/redistribution terms; Inno's output is fine, but include notices where required.

### 8.9 Versioning

- Use **0.3.0** for the first cross-platform release with Windows support; it signals a new platform, not a patch.
- Keep SemVer: `0.3.x` for fixes, `1.0.0` after the Windows and Linux validation bars are met.
- If Linux code changes are shared, rebuild and publish Linux assets under the same tag so the update checker and users see one coherent release.
- Keep the AUMID (`io.github.kaeru.Kaeru`) stable across versions; changing it breaks toasts/shortcuts.
- Keep the Inno AppId stable; changing it breaks upgrades.

### 8.10 Release notes

Every Windows release should state:

- Supported OS versions and the Windows 10 best-effort status.
- Installer vs portable differences (toasts, shortcut).
- SmartScreen/signing status.
- Tray overflow instructions for Windows 11.
- Modern Standby battery and user-initiated-sleep limitations.
- Display-only semantic difference.
- How to verify with `powercfg /requests` (elevated).
- Known issues and where to report them.
- SHA-256 checksums.

### 8.11 Release pipeline

```
commit/tag
  → CI: configure, build, ctest, windeployqt
  → package: portable ZIP + Inno setup
  → sign: exes, uninstaller, setup
  → verify: signtool, checksums, clean-VM smoke test
  → draft GitHub release (assets + notes)
  → manual Win11/Win10 validation sign-off
  → publish
  → winget manifest PR
```

Keep signing secrets in a protected CI environment; do not expose the certificate/token to pull requests. If signing is manual, document the exact commands and who holds the key.

---

## 9. Test and validation plan

### 9.1 Unit tests

Run the existing 20 suites on Windows first; fix compile/platform assumptions before adding new tests.

| Area | Existing | Windows action |
|---|---|---|
| Clocks/durations | `test_clocks` | Guard the Linux `BootTimeSource` assertion; add a Windows branch; keep fake-clock tests. |
| Coordinator/registry | `test_coordinator`, `test_registry` | Should pass unchanged; add a fake Windows backend test if useful. |
| Timer/session | `test_timerengine`, `test_manualawake`, `test_awakeduration` | Pass unchanged. |
| Storage/CSV | `test_storage`, `test_csv`, `test_worklog` | Pass with path fixes; Work Log remains deferred in the UI. |
| CLI/commands | `test_cliparser`, `test_notify` | Add `CliRunner` tests and IPC wire-format tests. |
| UI/tray | `test_traystate`, `test_theme`, `test_icons`, `test_windowgeometry` | Pass with offscreen; add DWM/plain-text assertions where testable. |
| Updates/settings | `test_updates`, `test_settings` | Pass; add Windows path/asset-filter tests. |

New tests to add:

1. **`test_windows_power`** — inject a fake `PowerRequestApi`; verify:
   - system mode sets only `SystemRequired`;
   - display mode sets `SystemRequired` + `DisplayRequired`;
   - both mode sets both;
   - failure of the display call clears the system call and reports failure;
   - release is idempotent;
   - resume recreates handles and keeps binding IDs;
   - a recreation failure emits `bindingLost`.
2. **`test_windows_ipc`** — start `LocalControlServer` with a temp pipe name; connect `QLocalSocket`; send valid/invalid/oversized JSON; assert exit codes and response shape; test the open/quit mapping with a fake app.
3. **`test_windows_autostart`** — use a temporary registry key path (inject the key) to test enable/disable/read/stale-path/`StartupApproved` parsing. Do not touch the real Run key in tests.
4. **`test_windows_cli`** — parse/format/exit-code matrix; UTF-8 output; not-running path.
5. **`test_windows_clock`** — `BootTimeSource::available()` true; monotonic; fake-clock determinism.

Do not unit-test the real power API or registry in CI; use fakes and keep the native smoke tests manual.

### 9.2 Manual validation matrix

| # | Environment | Install/tray | Keep awake | Sleep/resume | Autostart | Notifications | Theme/DPI | Upgrade |
|---|---|---|---|---|---|---|---|---|
| 1 | Windows 11 25H2, desktop, S3 | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ |
| 2 | Windows 11 25H2, laptop, Modern Standby, AC | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ |
| 3 | Windows 11 25H2, laptop, Modern Standby, battery | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ |
| 4 | Windows 11 24H2 (if in support) | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ |
| 5 | Windows 10 22H2, x64 | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ |
| 6 | Windows 11 ARM64 (optional) | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ | ☐ |

Mark each cell `pass`, `fail`, `partial`, or `not-run`. A blank cell is not a pass.

### 9.3 Power and sleep test procedures

#### Timed keep-awake (AC, traditional S3)

1. Set the power plan's sleep timeout to 1 minute and display timeout to 1 minute (test only; restore afterwards).
2. Start a 5-minute `both` session.
3. Wait 2–3 minutes without input. The system must not sleep; the display must stay on.
4. Run `powercfg /requests` in an elevated prompt; confirm Kaeru under SYSTEM and DISPLAY.
5. Turn Keep Awake off; confirm both entries disappear within ~1 second.
6. Repeat with `system` and `display`; record the expected differences.

#### Timed expiry

1. Start a 1-minute session (or the shortest supported custom duration).
2. Wait for expiry without interacting.
3. Confirm the request disappears, the tray shows OFF/Inactive, and the expiry notification appears (if enabled).
4. Confirm a new session can be started immediately.

#### Manual sleep (user-initiated)

1. Start an indefinite session.
2. Press the power button / close the lid / Start > Sleep.
3. The machine must sleep (Kaeru must not block it).
4. Wake it. Confirm Kaeru does not claim the old request is still active; if the session is still valid, confirm it re-acquires (check `powercfg /requests`); if it expired, confirm the expiry path.

#### Modern Standby on battery

1. Confirm the machine uses S0 low-power idle (`powercfg /a`).
2. Unplug AC; start a long session.
3. Let the machine enter Modern Standby; wait past the sleep timeout + 5 minutes.
4. Wake it; check `powercfg /requests` and Kaeru Diagnostics.
5. Expected: Windows terminated the request; Kaeru re-acquires if the session is still active, and states that the request may have been dropped while on battery.
6. Record the exact behavior; do not mark it a pass if the app silently claims continuous protection.

#### Suspend/resume with a short session

1. Start a 2-minute session.
2. Sleep for 5 minutes.
3. Wake; the session should have expired; the notification should fire; no request should remain.

#### Lock/unlock

1. Win+L; unlock.
2. Diagnostics should show the lock/unlock events (or `unavailable` if WTS registration failed).
3. Kaeru must not attempt to unlock or suppress the lock screen.

### 9.4 Autostart, tray, notifications, install

#### Autostart

1. Enable autostart in Settings; confirm the Run value path is quoted and points at the current exe.
2. Sign out and back in; Kaeru starts hidden; no window flash.
3. Open Task Manager > Startup apps; confirm Kaeru is listed and enabled.
4. Disable it there; reopen Kaeru; confirm it reports "disabled by Windows" and does not silently re-enable.
5. Use "Repair startup"; confirm it clears the override and the next sign-in starts Kaeru.
6. Uninstall; confirm the Run value is removed.

#### Tray

1. Fresh install; confirm the icon appears (or is in the overflow).
2. Follow the first-run hint to pin it; confirm it stays after an Explorer restart.
3. Left-click toggles; right-click opens the menu; the menu text is plain (no HTML tags).
4. Double-click does not toggle twice.
5. Tray tooltip shows status/remaining/limitation, truncated cleanly.
6. Kill/restart Explorer (`taskkill /f /im explorer.exe`, then start it); the icon returns.

#### Notifications

1. Expiry notification with notifications enabled/disabled in Kaeru.
2. Windows Settings > System > Notifications > Kaeru enabled/disabled.
3. Focus Assist/DND on/off.
4. Sound on/off.
5. Portable ZIP: confirm the balloon fallback and document that native toasts may not appear.

#### Install/uninstall/upgrade

1. Clean Windows 11 VM, standard user, no admin: install; confirm no UAC.
2. Confirm Start Menu shortcut, Add/Remove Programs entry, and `.exe` icon.
3. Launch; verify version/About.
4. Upgrade over the running app; confirm the installer prompts/handles it and settings survive.
5. Uninstall; confirm the app directory/shortcut are removed and `%APPDATA%`/`%LOCALAPPDATA%` data remains (unless the remove-data option was chosen).
6. Repeat on Windows 10 22H2.

### 9.5 Evidence template

Follow the repository's existing testing rule: exact command, environment, expected, actual, pass/fail/not-run, evidence path, limitations.

| Field | Example |
|---|---|
| ID | WIN-AWAKE-001 |
| Date/build | 2026-12-10 / `0.3.0-rc1` |
| OS | Windows 11 25H2 build 26200.x |
| Hardware | <make/model>, Modern Standby, AC |
| Scenario | 5-minute `both` session; sleep timeout 1 min |
| Steps/commands | GUI start; `powercfg /requests` (elevated) |
| Expected | Kaeru SYSTEM + DISPLAY; no sleep |
| Actual | ... |
| Status | pass / fail / partial / not-run |
| Evidence | `docs/evidence/win11-power-both.txt`, screenshot |

Store raw `powercfg` output and screenshots under `docs/evidence/` or attach them to the release PR. Do not label a mocked/fake-API unit test as native validation.

### 9.6 Acceptance criteria

- All 20 existing unit suites pass on Windows, plus the new Windows tests.
- No QtDBus dependency on Windows; `dumpbin /dependents` is clean.
- Timed/indefinite system and display requests verified with `powercfg /requests`.
- Sleep/resume and user-initiated sleep behave honestly.
- Modern Standby battery limitation is reproduced and documented, not hidden.
- Single instance/CLI/autostart/notifications/tray verified.
- Installer is per-user, signed, and passes clean-VM install/upgrade/uninstall.
- Windows 11 primary matrix pass; Windows 10 best-effort pass or explicitly listed as not-run.
- README/docs/checksums/known limitations published.

### 9.7 What cannot be automated

- Modern Standby behaviour on real hardware.
- Tray overflow/taskbar UX.
- SmartScreen reputation.
- Notification/Focus Assist behaviour.
- Mixed-DPI multi-monitor rendering.
- Installer/UAC/uninstall UX.
- Antivirus/EDR interference.

These require manual evidence; CI only proves the build and unit tests.

## 10. Risks, limitations, and honest claims

### 10.1 Risk register

| # | Risk | Likelihood | Impact | Mitigation | Residual |
|---|---|---|---|---|---|
| 1 | **Modern Standby on battery terminates requests** 5 min after the sleep timeout. | High (on Modern Standby laptops) | High (user thinks the machine is protected) | Disclose in UI/README; re-acquire on resume; battery warning for long sessions; test on real hardware. | Cannot be eliminated; only disclosed. |
| 2 | **User-initiated sleep** ends requests. | Certain | Medium | Do not fight it; re-acquire on resume if the session is still valid; state the rule. | By design. |
| 3 | **SmartScreen/AV warnings** on an unsigned installer. | High if unsigned | High (trust/conversion) | Sign with OV/EV or an OSS signing service; timestamp; publish checksums; submit AV false positives. | Reputation may take time. |
| 4 | **Tray icon hidden in Windows 11 overflow.** | High on first run | Medium | First-run hint; Settings/Diagnostics note; `ms-settings:taskbar` link; do not nag. | User action required. |
| 5 | **Qt/Windows 10 support window closes.** | Medium | High for Win10 users | Pin Qt 6.12; document Win10 EOL; plan a Win11-only future build. | Win10 is inherently unsupported. |
| 6 | **Autostart disabled by Windows** (`StartupApproved`). | Medium | Medium | Read/report the state; "Repair startup"; respect the user; no silent override. | Undocumented format; best-effort. |
| 7 | **Notifications suppressed** by Focus Assist/permissions. | Medium | Low–medium | Check `ToastNotifier.Setting`; fallback to balloon; Diagnostics; document. | System policy. |
| 8 | **IPC pipe security** (same machine, other user). | Low | High | `QLocalServer::UserAccessOption`, session-scoped name, size limits, fixed commands. | Low. |
| 9 | **Missing Qt plugin/DLL** on a clean machine. | Medium | High | `windeployqt`/deploy script; clean-VM smoke test; CI artifact test. | Low after testing. |
| 10 | **High contrast/DPI/theme regressions.** | Medium | Medium | High-contrast guard; per-monitor DPI manifest; 100/150/200 % tests; screenshots. | Cosmetic bugs may remain. |
| 11 | **Display-only semantics surprise.** | High | Low–medium | Map to system+display; explain why; test the wording. | Platform difference. |
| 12 | **Installer upgrade/running-app conflict.** | Medium | Medium | Stable AppId, `AppMutex`, `CloseApplications`, upgrade test. | User may need to quit manually. |
| 13 | **Antivirus/EDR flags a keep-awake utility.** | Low–medium | High | Sign, publish source, no hidden behavior, submit false positives; corporate allow-listing. | External. |
| 14 | **Time changes/sleep break countdowns.** | Medium | Medium | Keep wall-clock deadlines + boot clock; existing ADR-003 tests; manual sleep tests. | Edge cases remain. |
| 15 | **RDP/multi-session confusion.** | Low | Medium | Per-session mutex/pipe; test RDP disconnect/reconnect; no global state. | Low. |
| 16 | **GPL/Qt license non-compliance.** | Low | High | Ship LICENSE/notices; dynamic Qt; source tag; legal review. | Low. |

### 10.2 What Kaeru must not claim

- "Prevents sleep" without qualification. It prevents **automatic idle sleep** while a request is honored.
- "Works on battery" without the Modern Standby caveat.
- "Keeps the screen on" without noting that Windows display requests also keep the system awake.
- "Survives lid close/power button" — it does not, by design.
- "Keeps you working" or "tracks activity" — it does neither.
- "Certified/validated on Windows 10/11" until the evidence table is filled.

### 10.3 Claims that are safe

- "Requests that Windows keep the system awake for the selected duration."
- "Uses documented Windows power requests; verify with `powercfg /requests`."
- "Releases the request when you turn it off, when it expires, or when Kaeru exits."
- "Does not change your power plan, synthesize input, or require an account."
- "On battery, Windows may end the request during Modern Standby; Kaeru reports this honestly."

---

## 11. Phased implementation plan

### 11.1 Phase summary

| Phase | Goal | Key deliverables | Estimate | Exit criteria |
|---|---|---|---:|---|
| **0. Build baseline** | Make the repo configure/build on Windows without DBus. | CMake split, platform factory, stub/Windows backend skeleton, MSVC flags, tests compile. | 2–3 days | `kaeru.exe` launches on Windows; `ctest` runs; no QtDBus link. |
| **1. Keep-awake core** | Real Windows power requests + honest status. | `WindowsInhibitBackend`, capability mapping, reason strings, release/cleanup, resume recreation, diagnostics. | 4–6 days | `powercfg /requests` verified for system/display/both, off, expiry, resume. |
| **2. Desktop integration** | Make it a usable tray app. | Single instance, local IPC, CLI binary, autostart, notifications, theme/DWM, tray plain text/overflow, paths. | 5–7 days | Second launch, CLI, autostart, notifications, dark/light, tray all work. |
| **3. Packaging** | Produce installable, signed builds. | `.rc`/manifest/`.ico`, deploy, Inno installer, ZIP, CI, signing, winget manifest draft. | 3–5 days | Clean-VM install/upgrade/uninstall; signed setup; portable ZIP. |
| **4. Validation & release** | Prove it and publish honestly. | Full matrix, evidence, docs, screenshots, known limitations, release notes, tag, GitHub release, winget PR. | 6–10 days | Win11 primary matrix pass; Win10 best-effort recorded; no P0/P1; published. |

**Total:** 20–31 person-days; 24–37 with contingency. Calendar 6–9 weeks including QA/signing.

### 11.2 Week-by-week view

| Week | Focus | Output |
|---|---|---|
| 1 | Phase 0 + start Phase 1 | Windows build, platform split, power backend skeleton; first `powercfg` test. |
| 2 | Phase 1 | System/display/both, expiry/off, resume re-acquire, diagnostics; unit tests with fake API. |
| 3 | Phase 2 | Mutex/pipe, CLI, autostart, notifications, theme/DWM, tray; first usable build. |
| 4 | Phase 2 finish + Phase 3 | Packaging, installer, deploy, CI; unsigned MVP. |
| 5 | Phase 3 + Phase 4 | Signing, clean-VM tests, bug fixes. |
| 6 | Phase 4 | Win11 matrix, Win10 best-effort, evidence, docs. |
| 7 | Release | Final fixes, release notes, tag, publish, winget PR. |
| 8–9 | Buffer | Signing delays, hardware-specific issues, post-release fixes. |

### 11.3 MVP vs release

**MVP (2–3 weeks):** Windows build, power requests, tray, single instance, CLI, autostart, basic notifications, ZIP. No installer/signing; labelled preview. Useful for early feedback and for discovering Modern Standby/tray issues.

**Release (6–9 weeks):** MVP + installer, signing, full validation, docs, winget. Do not call the MVP "stable".

### 11.4 Ordering constraints

1. CMake/platform split must come first; nothing builds until QtDBus is optional.
2. Power backend before tray polish; the tray needs real status.
3. IPC before CLI/autostart? Autostart can be independent; CLI needs IPC.
4. Notifications depend on tray (balloon) or installer/AUMID (toast); do the balloon first.
5. Installer/signing after the binary is stable; signing certificates have lead time, so start procurement in week 1.
6. Validation after packaging; test the exact signed artifact, not a developer build.

### 11.5 Resourcing

| Role | Effort | Notes |
|---|---|---|
| Qt/C++ engineer | 15–22 days | Platform backend, IPC, integration, tests. |
| Windows/packaging engineer | 3–5 days | CMake, deploy, Inno, signing, CI; can overlap. |
| QA | 5–10 days | Manual matrix, evidence, regression. |
| Design/UX | 1–2 days | Tray overflow onboarding, display-mode wording, Windows conventions. |
| Release/legal | 1–2 days | Licensing, signing, checksums, winget. |
| Signing procurement | 1 day–4 weeks lead | Start early; external dependency. |

A single experienced developer can do the engineering; QA should be independent for the release sign-off.

---

## 12. Concrete file-level change list

### 12.1 Keep unchanged

| Path | Notes |
|---|---|
| `src/core/**` (except `Clock.cpp`) | State machine, timers, registry, coordinator, capability model, `AwakeDuration`, `TrayState`, `NotifyPolicy`. |
| `src/storage/**` (except `Database.cpp` permission guard) | SQLite schema/migrations/repositories/CSV; Work Log deferred. |
| `src/ui/pages/**`, `src/ui/widgets/**` | Keep Awake, Settings, Diagnostics, About pages; visual QA only. |
| `src/ui/CustomDurationDialog.*`, `src/ui/Icons.*` | Portable. |
| `src/ui/MainWindow.*`, `src/ui/WindowGeometry.h` | Minor DWM/geometry hooks; otherwise keep. |
| `src/app/CommandRouter.*`, `CliParser.*`, `RecoveryManager.*`, `WorkSessionManager.*` | Portable command/session logic. |
| `src/app/UpdateChecker.*` | Portable; add Windows asset filtering. |
| `resources/icons/frog/**` | Keep the artwork; add `.ico` derived from it. |
| `LICENSE`, `docs/**` | Keep; add Windows docs/ADRs. |
| `debian/**`, `*.desktop`, `*.metainfo.xml`, `kaeru.1` | Keep for Linux builds; exclude from Windows. |

### 12.2 Modify

| Path | Change |
|---|---|
| `CMakeLists.txt` | Platform-conditional QtDBus/sources; MSVC flags; Windows resources; GUI/CLI targets; deploy/install rules; raise CMake minimum; add Windows tests. |
| `src/app/main.cpp` | Split into `main_gui.cpp`/`main_cli.cpp` (or guard the existing file); remove unconditional DBus; set AUMID; console handling. |
| `src/app/Application.{h,cpp}` | Use `Platform.h` factory; generic `PowerMonitor`; resume re-acquire; Windows limitation/diagnostics text; no logind names in shared code. |
| `src/app/Paths.{h,cpp}` | Windows Roaming/Local paths; keep test sandbox; Linux branches. |
| `src/app/Settings.cpp` | Windows INI path; guard `QFile::setPermissions`. |
| `src/app/ControlService.*` | Linux-only; exclude from Windows target (or refactor to a shared dispatcher). |
| `src/core/Clock.cpp` | Add `Q_OS_WIN` boot-clock branch. |
| `src/storage/Database.cpp` | Guard POSIX permission call; no schema change. |
| `src/ui/TrayController.{h,cpp}` | Guard StatusNotifierWatcher; plain-text Windows menu; click/debounce decision; overflow hint; tooltip truncation. |
| `src/ui/Theme.{h,cpp}` | `QStyleHints` colour scheme; DWM dark title bar; high-contrast guard. |
| `src/app/UpdateChecker.cpp` | Windows asset filter/channel; do not offer `.deb`. |
| `tests/unit/test_clocks.cpp` | Platform guard for `BootTimeSource`; Windows branch. |
| `README.md` | Windows section, install, limitations, verification, support status. |
| `CHANGELOG.md` | 0.3.0 Windows entry. |
| `docs/testing.md` | Windows matrix/evidence rules. |
| `docs/capability-matrix.md` | Windows rows with honest status. |
| `docs/architecture.md` | Windows platform layer/factory. |
| `PROJECT_SPEC.md` | Add a Windows platform addendum; do not silently rewrite the Linux mission. |

### 12.3 Add

| Path | Purpose | Approx. LOC |
|---|---|---:|
| `src/platform/Platform.h` / `Platform.cpp` | Factory for platform adapters; no `#ifdef` in `Application`. | 60–100 |
| `src/platform/windows/WindowsInhibitBackend.{h,cpp}` | Power requests, capability mapping, resume recreation. | 250–350 |
| `src/platform/windows/WindowsPowerMonitor.{h,cpp}` | Suspend/resume, AC/DC, Modern Standby diagnostics. | 150–220 |
| `src/platform/windows/WindowsLockMonitor.{h,cpp}` | WTS lock/unlock. | 100–150 |
| `src/platform/windows/WindowsMessageWindow.{h,cpp}` | Hidden top-level window/WndProc. | 120–180 |
| `src/platform/windows/WindowsAutostartBackend.{h,cpp}` | HKCU Run + `StartupApproved`. | 120–180 |
| `src/platform/windows/WindowsNotifications.{h,cpp}` | Toast/balloon, AUMID, settings check. | 180–280 |
| `src/platform/windows/WindowsSingleInstance.{h,cpp}` | Mutex + local-socket forwarding. | 100–150 |
| `src/platform/windows/LocalControlServer.{h,cpp}` | NDJSON IPC, same-user access, dispatch. | 180–250 |
| `src/platform/windows/WindowsThemeWatcher.{h,cpp}` | `QStyleHints`/DWM/high contrast. | 80–120 |
| `src/platform/windows/WindowsPaths.{h,cpp}` (or extend `Paths`) | Known-folder paths. | 40–60 |
| `src/app/CliRunner.{h,cpp}` | Shared CLI parse/format/exit codes. | 120–180 |
| `src/app/main_gui.cpp` | GUI entry; AUMID; single instance; main window. | 80–120 |
| `src/app/main_cli.cpp` | Console entry; local socket; UTF-8/exit codes. | 100–150 |
| `packaging/windows/kaeru.iss` | Inno Setup script. | 100–150 |
| `packaging/windows/kaeru.manifest` | `asInvoker`, PerMonitorV2, long paths, supportedOS. | 30–50 |
| `packaging/windows/kaeru.rc.in` | Icon, version info, manifest resource. | 40–60 |
| `packaging/windows/build.ps1` | Configure/build/deploy/package helper. | 80–120 |
| `resources/icons/frog/kaeru.ico` | Multi-size exe/installer icon. | binary |
| `.github/workflows/windows.yml` | CI build/test/deploy/package. | 60–100 |
| `CMakePresets.json` | Windows presets. | 40–60 |
| `docs/windows.md` | Install/usage/troubleshooting/limitations. | 150–250 |
| `docs/windows-validation.md` | Evidence table/procedures. | 150–250 |
| `docs/ADR-009-windows-platform.md` | Decision record for power requests, IPC, packaging. | 80–120 |
| `THIRD_PARTY_NOTICES.md` | Qt/C++/WinRT/Inno notices. | 40–80 |
| `tests/unit/test_windows_power.cpp` | Fake power API tests. | 150–250 |
| `tests/unit/test_windows_ipc.cpp` | Local socket/protocol tests. | 100–180 |
| `tests/unit/test_windows_autostart.cpp` | Temp registry tests. | 100–180 |
| `tests/unit/test_windows_cli.cpp` | CLI/exit-code tests. | 80–150 |

### 12.4 Exclude from the Windows build

- `src/platform/PortalInhibitBackend.*`
- `src/platform/LogindInhibitBackend.*`
- `src/platform/LogindPowerMonitor.*`
- `src/platform/LockMonitor.*` (Linux implementation; keep the class name for the interface if desired)
- `src/platform/Notifications.*` (Linux implementation)
- `src/platform/AutostartBackend.*` (Linux implementation)
- `src/platform/SingleInstance.*` (Linux implementation)
- `src/platform/ThemeWatcher.*` (Linux implementation)
- `src/app/ControlService.*`
- `debian/**`, `resources/*.desktop`, `resources/*.metainfo.xml`, `kaeru.1`

Move the Linux implementations under `src/platform/linux/` to keep the tree clear; do not delete them.

### 12.5 Estimated change size

| Category | Lines |
|---|---:|
| New Windows platform/runtime code | 1,500–2,000 |
| New CLI/IPC/factory code | 300–500 |
| New tests | 500–800 |
| Packaging/CI/docs | 500–800 |
| Modified existing code | 400–700 |
| **Total touched** | **3,200–4,800** |

This is consistent with the 85–90 % reuse estimate: the product code stays, the platform edges are rebuilt.

---

## 13. Release checklist

### 13.1 Before the release

- [ ] Windows 11 primary matrix passes; Windows 10 best-effort is recorded (pass or explicit not-run).
- [ ] `powercfg /requests` evidence for system/display/both, off, expiry.
- [ ] Modern Standby battery behaviour reproduced and documented.
- [ ] User-initiated sleep behaviour verified; no claim of blocking it.
- [ ] All unit tests pass; no compiler warnings at `/W4`.
- [ ] No QtDBus dependency (`dumpbin /dependents kaeru.exe`).
- [ ] Single instance, CLI, autostart, notifications, tray, theme/DPI verified.
- [ ] Installer clean-VM install/upgrade/uninstall; no admin; data preserved.
- [ ] Portable ZIP smoke-tested.
- [ ] Unsigned-build SmartScreen behaviour recorded (if signing is delayed).
- [ ] `LICENSE`, `THIRD_PARTY_NOTICES.md`, source tag ready.
- [ ] README/docs/known limitations/checksums ready.
- [ ] Version numbers consistent across `CMakeLists.txt`, `.rc`, installer, About page.
- [ ] AUMID/AppId/Inno AppId stable and documented.

### 13.2 Build and sign

- [ ] Clean build from a fresh clone on a clean VM.
- [ ] `windeployqt`/deploy script produces the full plugin set.
- [ ] Sign `kaeru.exe`, `kaeru-cli.exe`, uninstaller, setup.
- [ ] Timestamped signatures verified with `signtool verify /pa /v`.
- [ ] SHA-256 checksums generated from signed artifacts.
- [ ] Symbols/PDBs archived separately.

### 13.3 Publish

- [ ] Draft GitHub release with assets, notes, checksums, limitations.
- [ ] Install the exact published setup on a clean VM; launch; quick smoke.
- [ ] Publish.
- [ ] Submit/update the winget manifest.
- [ ] Announce with the Windows 10 best-effort and Modern Standby caveats.
- [ ] Monitor issues for SmartScreen/tray/notification reports.

### 13.4 Post-release

- [ ] Triage crash/ANTIVIRUS/tray reports.
- [ ] Add evidence rows for any "not-run" items as hardware becomes available.
- [ ] Plan 0.3.x fixes; keep the AUMID/AppId stable.
- [ ] Revisit Windows 11 style/ARM64/MSIX only after 0.3.x stabilizes.

---

## 14. Decisions and open questions

### 14.1 Recommended decisions

| # | Decision | Recommendation | Why |
|---|---|---|---|
| 1 | Qt version | **Qt 6.12.x** (or the newest series that still supports Windows 10) | Last documented Win10 support; modern `QStyleHints`; verify patch/LTS status. |
| 2 | Windows 10 support level | **Best-effort, labelled** | OS is out of support; Qt drops Win10 after 6.12; don't overpromise. |
| 3 | Packaging | **Per-user Inno Setup + portable ZIP** | No admin, Start Menu/AUMID, simple upgrades; ZIP for trial. |
| 4 | Signing | **Apply to SignPath/OSS signing; fallback OV; avoid unsigned stable** | SmartScreen is the main adoption blocker. |
| 5 | CLI | **Separate `kaeru-cli.exe` console binary** | Reliable stdout/exit codes; no console flash; testable. |
| 6 | Tray left-click | **Keep toggle, add debounce + docs** | Preserves Kaeru's identity; revisit after usability test. |
| 7 | Display-only mode | **Map to system+display and disclose** | Windows cannot guarantee display-only through the sleep timeout. |
| 8 | Notifications | **Balloon baseline, native toast for release** | Works everywhere; toast adds Action Center/polish. |
| 9 | AUMID | **Keep `io.github.kaeru.Kaeru`** | Stable identity; valid AUMID; no user-visible change. |
| 10 | Version | **0.3.0** | New platform, not a patch; SemVer. |
| 11 | Settings/data paths | **Roaming INI + Local DB/cache** | Windows conventions; settings roam, data stays local. |
| 12 | MSIX/Store | **No for v1** | Autostart/identity/packaging redesign; not needed to ship. |
| 13 | Installer scope | **Per-user only** | No admin; matches HKCU Run; simpler support. |
| 14 | Portable mode | **ZIP with normal per-user paths; true portable later** | Avoid a second path model in v1. |

### 14.2 Open questions for the owner

1. **Windows 10 commitment:** Is Windows 10 a hard requirement for 2027, given EOL and Qt 6.12? If not, target Windows 11 only and use a newer Qt.
2. **Signing budget:** Is there budget for an OV/EV certificate, or should we apply to an OSS signing service? This determines the release timeline.
3. **ARM64:** Is a native Windows 11 ARM64 build required, or is x64 emulation acceptable for v1?
4. **Enterprise/MSI:** Do any users need GPO/MSI deployment? If yes, add WiX after the Inno release.
5. **Native Windows 11 look:** Is Fusion + custom QSS acceptable, or is the `windows11` style a requirement? The latter is a visual redesign, not a port blocker.
6. **CLI on PATH:** Should the installer add `kaeru-cli` to the user PATH, or is the full path/documentation enough?
7. **Version alignment:** Should the Windows release share the Linux 0.3.0 tag/assets, or use a separate Windows channel? Shared is simpler for the update checker.
8. **Tray click convention:** Keep left-click toggle, or switch to Windows-style open? Test with real users before deciding.
9. **Notification click:** Is informational toast enough, or is click-to-open required (COM activator, more work)?
10. **Publisher identity:** Use "Emne-Eiji" as CompanyName/AppPublisher, or a different legal name? This appears in the installer, `.rc`, and Store/winget metadata.

### 14.3 Minimum decisions before Phase 0

- Qt version and Windows 10 commitment.
- Signing route (start procurement immediately).
- Installer scope (recommend per-user).
- CLI binary strategy (recommend two binaries).
- Whether the Linux 0.2.0 tree must keep building unchanged (recommend yes).

---

## 15. Appendices

### Appendix A — Windows API quick reference

| API | Header / library | Minimum | Use in Kaeru |
|---|---|---|---|
| `PowerCreateRequest` | `winbase.h` / kernel32 | Windows 7 | Create a power request with a reason. |
| `PowerSetRequest` | `winbase.h` / kernel32 | Windows 7 | Increment system/display request. |
| `PowerClearRequest` | `winbase.h` / kernel32 | Windows 7 | Decrement request. |
| `CloseHandle` | `handleapi.h` / kernel32 | — | Free the request object. |
| `RegisterSuspendResumeNotification` | `winuser.h` / user32 | Windows 8 | Receive `PBT_APMSUSPEND`/resume on Modern Standby. |
| `PowerRegisterSuspendResumeNotification` | `powrprof.h` / powrprof | Windows 8 | Callback alternative; marshal to Qt. |
| `WTSRegisterSessionNotification` | `wtsapi32.h` / wtsapi32 | Windows XP | Lock/unlock notifications. |
| `WTSUnRegisterSessionNotification` | `wtsapi32.h` / wtsapi32 | Windows XP | Cleanup. |
| `QueryInterruptTime` | `realtimeapiset.h` / kernel32 | Windows 10 1607 | Boot-time clock including sleep. |
| `GetTickCount64` | `sysinfoapi.h` / kernel32 | Windows Vista | Fallback boot clock. |
| `CreateMutexW` | `synchapi.h` / kernel32 | — | Single instance (`Kaeru.SingleInstance`). |
| `ProcessIdToSessionId` | `processthreadsapi.h` / kernel32 | — | Session-scoped pipe name. |
| `GetSystemPowerStatus` | `winbase.h` / kernel32 | — | AC/battery diagnostics. |
| `DwmSetWindowAttribute` | `dwmapi.h` / dwmapi | Vista | Dark title bar (attribute 20/19). |
| `SetCurrentProcessExplicitAppUserModelID` | `shobjidl_core.h` / shell32 | Windows 7 | AUMID for toasts/taskbar. |
| `SystemParametersInfoW(SPI_GETHIGHCONTRAST)` | `winuser.h` / user32 | — | High-contrast guard. |
| `WTSRegisterSessionNotification` | `wtsapi32.h` / wtsapi32 | — | Lock/unlock. |

### Appendix B — Windows paths and registry

| Item | Path/value |
|---|---|
| Settings | `%APPDATA%\Kaeru\kaeru.ini` |
| Database | `%LOCALAPPDATA%\Kaeru\kaeru.db` |
| Cache | `%LOCALAPPDATA%\Kaeru\cache` |
| Logs | `%LOCALAPPDATA%\Kaeru\logs\kaeru.log` |
| Autostart | `HKCU\Software\Microsoft\Windows\CurrentVersion\Run\Kaeru` |
| Startup override | `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run\Kaeru` |
| Install dir | `%LOCALAPPDATA%\Programs\Kaeru` |
| Uninstall entry | `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\{AppId}_is1` (Inno) |
| AUMID | `io.github.kaeru.Kaeru` |
| Mutex | `Kaeru.SingleInstance` (session-local) |
| Pipe | `Kaeru.Control.<sessionId>` (same-user ACL) |

### Appendix C — Proposed Windows capability matrix (to be filled with evidence)

| Capability | Planned status | Backend | Notes |
|---|---|---|---|
| Prevent automatic system sleep | **planned, verify** | Windows power request | `powercfg /requests` evidence. |
| Keep display awake | **planned, partial semantics** | Display request + system request | Display-only implies system awake. |
| Single replaceable session | **carry-over** | coordinator | No stacking. |
| Timed expiry | **carry-over** | wall deadline | Sleep/resume test. |
| Turn off/suppression | **carry-over** | coordinator | New duration resumes. |
| Suspend/resume detection | **planned, verify** | power broadcast | Re-acquire on resume. |
| Screen lock detection | **planned, verify** | WTS | Deferred Work Log only. |
| Tray icon | **planned, verify** | QSystemTrayIcon | Overflow caveat. |
| No-tray fallback | **carry-over** | fallback window | Rare on Windows. |
| Notifications | **planned, verify** | toast/balloon | AUMID/shortcut. |
| Autostart | **planned, verify** | HKCU Run | `StartupApproved` caveat. |
| Single instance/IPC | **planned, verify** | mutex/pipe | Per-session, same-user. |
| Installer | **planned, verify** | Inno | Per-user, signed. |
| Work Log | **deferred** | SQLite | Database not opened. |
| Idle detection | **unavailable** | — | Out of scope. |
| Battery guard | **not evaluated** | — | Out of scope. |

### Appendix D — IPC protocol summary

Request (one line, max 64 KiB):

```json
{"version":1,"args":["status","--json"]}
```

Response (one line):

```json
{"version":1,"exitCode":0,"stdout":"...","stderr":""}
```

Rules:

- Only the fixed `CliParser`/`CommandRouter` commands are accepted.
- Malformed/oversized → exit code 2.
- No running instance → CLI exit code 3 (client-side).
- Denied/unsupported → 5; other failure → 4.
- The server is same-user only (`QLocalServer::UserAccessOption`).

### Appendix E — References

- Microsoft, **PowerSetRequest** (Modern Standby/DC and user-initiated sleep caveats): <https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-powersetrequest>
- Microsoft, **PowerCreateRequest**: <https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-powercreaterequest>
- Microsoft, **System power states / Modern Standby**: <https://learn.microsoft.com/en-us/windows/win32/power/system-power-states>
- Microsoft, **RegisterSuspendResumeNotification**: <https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registersuspendresumenotification>
- Microsoft, **PBT_APMSUSPEND**: <https://learn.microsoft.com/en-us/windows/win32/power/pbt-apmsuspend>
- Microsoft, **WTSRegisterSessionNotification**: <https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsregistersessionnotification>
- Microsoft, **QueryInterruptTime**: <https://learn.microsoft.com/en-us/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryinterrupttime>
- Microsoft, **Enable desktop toast notifications through an AppUserModelID**: <https://learn.microsoft.com/en-us/windows/win32/shell/enable-desktop-toast-with-appusermodelid>
- Microsoft, **ToastNotificationManager / notifications overview**: <https://learn.microsoft.com/en-us/windows/apps/design/shell/tiles-and-notifications/>
- Microsoft, **Windows 10 end of support**: <https://learn.microsoft.com/en-us/lifecycle/products/windows-10-home-and-pro>
- Qt, **Supported platforms (Qt 6.12)**: <https://doc.qt.io/qt-6/supported-platforms.html>
- Qt, **QStyleHints::colorScheme**: <https://doc.qt.io/qt-6/qstylehints.html#colorScheme-prop>
- Qt, **QLocalServer**: <https://doc.qt.io/qt-6/qlocalserver.html>
- Qt, **QSystemTrayIcon**: <https://doc.qt.io/qt-6/qsystemtrayicon.html>
- Qt, **Deploying Qt applications on Windows**: <https://doc.qt.io/qt-6/windows-deployment.html>
- Inno Setup, **Icons section / AppUserModelID**: <https://jrsoftware.org/ishelp/index.php?topic=iconssection>
- Inno Setup, **Setup section / AppMutex**: <https://jrsoftware.org/ishelp/index.php?topic=setup_appmutex>
- winget, **manifest repository**: <https://github.com/microsoft/winget-pkgs>
- SignPath Foundation (OSS signing): <https://signpath.org/>
- Microsoft, **Trusted Signing**: <https://learn.microsoft.com/en-us/azure/trusted-signing/>

### Appendix F — Glossary

| Term | Meaning |
|---|---|
| **AUMID** | AppUserModelID; the identity used by the taskbar, toasts, and shortcuts. |
| **Modern Standby** | Windows S0 low-power idle; the system stays partially active instead of S3 sleep. |
| **Power request** | A per-process Windows object that asks the system/display to stay awake. |
| **S3** | Traditional sleep; the system appears off and resumes from RAM. |
| **WTS** | Windows Terminal Services; session notifications (lock/unlock/logon). |
| **DWM** | Desktop Window Manager; controls the native title bar/caption. |
| **NDJSON** | Newline-delimited JSON; one JSON object per line. |
| **PerMonitorV2** | Windows DPI-awareness mode; Qt 6 supports it. |
| **StartupApproved** | Undocumented registry state used by Task Manager to enable/disable startup entries. |

---

*This report is an engineering assessment, not a claim of Windows validation. Every `[planned]`/`[verify]` item must be exercised on real Windows 10/11 hardware and recorded in `docs/windows-validation.md` before the release is called supported.*

