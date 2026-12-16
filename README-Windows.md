# Kaeru on Windows

Kaeru's Windows build keeps the same model as the Linux app: a temporary,
revocable request that prevents automatic sleep and display blanking, with a
clear report of what Windows actually confirmed. It is a Qt 6 Widgets tray app;
there is no service, driver, telemetry, or synthesized input activity.

Kaeru 0.3.2 for Windows targets **Windows 11 x64**. The 0.3.2 Release build and
the full automated suite (27/27) passed on Windows 11 x64, and the installed
0.3.2 app was exercised for CLI/version reporting, GUI navigation, and
fullscreen screensaver runs on 16 December 2026. Windows 10 x64 is not tested
and is not claimed as supported. The Windows build requires Qt 6.5+ for system
colour-scheme tracking (ADR-009); 0.3.2 was built with Qt 6.8.3 and MinGW 13.1.
The Linux build keeps the project's Qt 6.2 floor.

0.3.2 is the first stable release; the superseded 0.3.1 pre-release remains
available as historical material. Download the Windows packages from the
[GitHub Releases page](https://github.com/Emne-Eiji/kaeru/releases).

## Run

- `kaeru.exe` starts the GUI. Closing the window hides it while the tray icon
  is available.
- `kaeru.exe --background` starts hidden, which is what autostart uses.
- The **Screen Saver** page (also in the tray menu, above Open Kaeru) previews
  and runs the built-in screensavers and imports data-only screensaver
  packages. Running a screensaver never changes Keep Awake state, and on
  system suspend it stops without auto-restarting.
- The tray icon's left click toggles Keep Awake with the last selected
  duration (250 ms debounce). Right click opens the menu: status, turn off,
  duration choices, Open Kaeru, Settings, Quit.
- On Windows 11 a new tray icon may be in the taskbar overflow. Kaeru shows a
  one-time hint; you can drag the frog onto the visible taskbar at any time.

`kaeru.exe` is a GUI-subsystem binary. Use the console companion for reliable
scripting output and exit codes:

```powershell
kaeru-cli.exe status [--json]
kaeru-cli.exe diagnostics [--json]
kaeru-cli.exe awake on --duration 30m --mode system|display|both
kaeru-cli.exe awake indefinite
kaeru-cli.exe awake off
kaeru-cli.exe open
kaeru-cli.exe quit
```

Exit codes: `0` ok, `2` usage, `3` not running, `4` failed, `5` denied.
Commands are forwarded over a same-user local pipe to the running GUI, so the
GUI and CLI share one state and one command implementation.

## What maps to what

| Kaeru concept | Windows implementation |
|---|---|
| Keep awake | `PowerCreateRequest` + `PowerSetRequest` (`SystemRequired`, plus `DisplayRequired` for the display mode) |
| Request replacement | One logical manual session; a new duration replaces the old binding without a release gap |
| Suspend/resume | Hidden window receives `WM_POWERBROADCAST`; `RegisterSuspendResumeNotification` covers Modern Standby |
| Screen lock | `WTSRegisterSessionNotification` (observe only) |
| Single instance | Named mutex + `QLocalServer` named pipe, JSON-line protocol |
| Autostart | `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`, quoted path, `StartupApproved` read/repair |
| Notifications | `QSystemTrayIcon::showMessage` tray notification (AUMID `io.github.kaeru.Kaeru`) |
| Theme | `QStyleHints::colorScheme` + Fusion palette + DWM immersive dark title bar |
| Settings/data | `%APPDATA%\Kaeru\kaeru.ini`, `%LOCALAPPDATA%\Kaeru` |

Display-only mode is mapped to **system + display**, because Windows power
requests cannot guarantee a display-only hold through the system sleep timeout.
Diagnostics says so; Kaeru does not claim a guarantee it cannot provide.

When notifications are enabled and “Play a sound with notifications” is on,
Kaeru uses the standard Windows notification beep. Actual audibility still
depends on the Windows sound scheme and volume.

## Autostart and Windows' own switch

Settings > Startup writes only Kaeru's own per-user Run value. Windows can
disable that entry in **Settings > Apps > Startup** without deleting it. Kaeru
reads the `StartupApproved` value and reports that state; the
**Repair startup entry** button rewrites the path and clears the Windows-level
disable for this app. Kaeru never enables itself silently and never uses a
service or scheduled task.

## Build

```powershell
$env:Path = "C:\Qt\6.8.3\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;" + $env:Path
cmake -S . -B build-win -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/mingw_64" `
  -DCMAKE_CXX_COMPILER="C:/Qt/Tools/mingw1310_64/bin/g++.exe" `
  -DCMAKE_MAKE_PROGRAM="C:/Qt/Tools/Ninja/ninja.exe"
cmake --build build-win
```

`resources/windows/kaeru.rc` supplies the icon, manifest (PerMonitorV2 DPI),
supported-OS declaration, and version resource. The resource is compiled by a
quoted `windres` custom command because CMake's normal RC rule breaks when the
checkout path contains spaces.

### Tests

Tests never touch the real profile: they set `KAERU_TEST_HOME`, and the
autostart test points the adapter at `HKCU\Software\KaeruTest` scratch keys
through `KAERU_AUTOSTART_RUN_KEY` / `KAERU_AUTOSTART_APPROVED_KEY`.

```powershell
ctest --test-dir build-win --output-on-failure
```

### Version ordering and upgrades

Kaeru 0.3.2 uses ordinary semantic version ordering for the single-instance
lock, with no legacy-protocol handshake:

- an older running version is asked to quit before the newer launch becomes
  primary;
- the same version forwards activation to the running instance;
- an older launch leaves a newer primary running and forwards activation.

The Windows build reports its version through the normal `__version__` control
command, with `status --json` retained as the ordinary fallback for builds that
do not implement it. `kaeru-cli.exe --version` and `status --json` must both
report `0.3.2`.

### Windows 0.3.2 validation

Windows 0.3.2 was built in Release configuration with Qt 6.8.3 and MinGW 13.1.
On 16 December 2026, `ctest --test-dir build-win-0.3.2-check --output-on-failure`
with the Qt/MinGW runtime on `PATH` and a disposable `KAERU_TEST_HOME` passed
all 27/27 suites (9.28 s). The installed 0.3.2 app reported version `0.3.2`
through `kaeru-cli.exe --version` and its executable version resources; CLI
version reporting, the Keep Awake start/stop workflow, GUI navigation, and
fullscreen Neon Horizon and Color Shift runs were exercised on Windows 11 x64.
Release package checksums matched the local release assets.

The 0.3.2 pass was a build/test and runtime verification during documentation
preparation; full installer/portable lifecycle testing and an upgrade-from-0.3.1
rehearsal were not re-run in that pass. The full validation summary, including
the checks that were not performed, is in
[docs/windows-validation.md](docs/windows-validation.md).

### Historical 0.3.1 validation (8 December 2026)

Windows 0.3.1 was built and validated on Windows 11 x64 at commit
`37681350535398f46a936c29b2b93f366bc1b661`:

- Release build: 167/167 steps, 0 errors.
- Full CTest: 23/23 suites; focused `test_version` 11/11,
  `test_singleinstance` 9/9 and `test_updates` 16/16.
- Verified at runtime: CLI durations and expiry, GUI and themes, tray,
  autostart, single-instance forwarding, notification delivery, settings
  persistence, the portable ZIP and the full installer lifecycle.
- Version `0.3.1` is reported by the CLI, the GUI About page, the executable
  version resource and the installer.

The public 0.3.1 validation summary, including the checks that were not
performed, is retained in [docs/windows-validation.md](docs/windows-validation.md).

### Portable deployment

Run `scripts/deploy-windows.ps1` after building. It stages both executables,
the Qt runtime and plugins, the READMEs, license, and third-party notices in
`dist/stage`, then creates
`dist/kaeru-<version>-windows-x64-portable.zip`. Notifications use the Windows
tray notification mechanism in both builds; native WinRT toast integration is
not implemented. The application can request the standard Windows notification
sound when enabled, but audible playback was not independently verified.

### Installer

`scripts/build-installer.ps1` runs the portable deployment and compiles
`packaging/windows/kaeru.iss` with Inno Setup 6.3+ (6.x or 7.x):

```powershell
winget install JRSoftware.InnoSetup
powershell -ExecutionPolicy Bypass -File scripts/build-installer.ps1
```

The result is `dist/kaeru-<version>-windows-x64-setup.exe` plus
`SHA256SUMS.txt`. The installer is per-user (`%LOCALAPPDATA%\Programs\Kaeru`),
requires no elevation, creates the Start Menu shortcut with the Kaeru AUMID,
and never enables autostart itself. Uninstalling removes only this
installation's Run value and Windows `StartupApproved` state; settings in
`%APPDATA%\Kaeru` and local data are preserved. Local builds leave the
uninstaller unsigned; a release build with a certificate should set
`SignedUninstaller=yes` and configure `SignTool` (`iscc /Ssigntool=...`).
An unsigned build triggers SmartScreen.

## Verification notes

See [docs/windows-validation.md](docs/windows-validation.md) for the 0.3.2
verification record, the historical 0.3.1 and Stage B (0.3.0) evidence, and
the known limitations.

- `powercfg /requests` in an elevated prompt shows Kaeru's active power
  request and its reason string.
- Windows always ends power requests on user-initiated sleep. Kaeru re-creates
  its handles on resume while preserving the logical request and deadline.
- Windows may end a request during Modern Standby on battery; this is a
  platform limitation, reported in Diagnostics rather than hidden.
- Quitting Kaeru releases every request; closing the main window hides Kaeru
  while the tray remains available. Nothing is persisted in global power
  settings.
- Kaeru for Windows exposes Keep Awake, Screen Saver, Settings, Diagnostics,
  and About. Focus, Work Log, and Reports remain compiled but are not exposed
  in 0.3.2; the Work Log database is not opened or modified.
