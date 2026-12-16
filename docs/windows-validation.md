# Windows validation record

> **Validation records.** The Stage B sections below describe the 0.3.0 builds
> and the same-version legacy handshake that was used to distinguish two 0.3.0
> binaries. That handshake was removed in 0.3.1. Current single-instance
> behaviour uses ordinary semantic version ordering. The 0.3.1 and 0.3.2
> records follow later in this file; see
> [Windows 0.3.2 validation (16 December 2026)](#windows-032-validation-16-december-2026)
> for the current stable release pass. The Stage B artifacts and hashes remain
> historical evidence and are not 0.3.1 or 0.3.2 release artifacts.

## Stage B result — 6 December 2026

This record covers the Stage B rebuild, runtime validation, and packaging of the
Windows port on Windows 11. The published source tree under test was
`cda95a28e4c8066bcde801064474f34d50a9cdc0` on `main`.

One same-version single-instance gap was found and corrected during validation
(see [Same-version takeover correction](#same-version-takeover-correction)).
The final binaries and packages were rebuilt from that corrected tree, whose
content is committed locally as `3f524f7`. The binaries therefore correspond to
`cda95a2` plus `3f524f7`, not to `cda95a2` alone. At validation time `3f524f7`
was local-only; no push, tag, release, upload, or version change was performed.

> **Stage B.1 correction — 6 December 2026:** The legacy marker was hardened
> after review. The Stage B artifacts in `dist/0.3.0/windows-final/` were built
> with the earlier marker and are historical evidence only. They must not be
> treated as final 0.3.0 Windows release artifacts. Rebuild and revalidate on
> Windows 11 from the Stage B.1 commit before publication.

**Stage B verdict:** ready for owner review. Every required check that could be
exercised on the available hardware passed. The remaining gaps are listed under
[Not tested or blocked](#not-tested-or-blocked) and are not claimed as verified.
The Stage B.1 correction requires a fresh Windows rebuild and runtime pass;
Linux unit tests do not replace that validation.

## Environment

| Item | Value |
| --- | --- |
| Operating system | Windows 11 Home 21H2, 10.0.22000.2538, x64 |
| Qt | 6.8.3, `mingw_64` |
| Compiler | MinGW GCC 13.1.0 (x86_64-posix-seh-rev1) |
| CMake / generator | 3.30.5 / Ninja 1.12.1 |
| Inno Setup | 6.7.4 |
| Build type | Release |
| Build directory | `build-stageb` (clean configure) |
| Test isolation | disposable `KAERU_TEST_HOME` profiles and `HKCU\Software\KaeruStageB` scratch autostart keys |

## Build and automated tests

| Check | Result | Detail |
| --- | --- | --- |
| Clean configure and build | PASS | 167/167 steps, 0 errors, 36 warnings |
| Warning breakdown | Accepted | 35 `QDateTime` deprecation warnings, 1 `FARPROC` cast warning; no new warnings introduced by the takeover fix |
| Incremental rebuild after fix | PASS | 33/33 steps, 0 warnings |
| CTest after fix | PASS | 23/23 suites, 38.29 s, `build-stageb-ctest-after-fix.log` |
| Update-checker cases | PASS | 16/16 cases, `24-test_updates.txt` |
| Single-instance cases | PASS | 6/6 cases, `24-test_singleinstance.txt` |

The build logs are kept outside the public package at the repository root:
`build-stageb-configure.log`, `build-stageb-build.log`,
`build-stageb-rebuild.log`, and `build-stageb-ctest-after-fix.log`.

## Final artifacts

All artifacts are in `dist/0.3.0/windows-final/`. The historical
`dist/0.3.0/windows-prebuild/` directory was not modified.

| Artifact | SHA-256 |
| --- | --- |
| `kaeru.exe` (inside the packages) | `dc47448c3599282775f17e7dfa31cc266de72df7a8d973d4330b35d3356d8b1e` |
| `kaeru-cli.exe` (inside the packages) | `69fccb095f5f293730833daa86044f494c7373610ccf8a2e08768ad74959e6df` |
| `kaeru-0.3.0-windows-x64-setup.exe` | `ce769622099130894f5f0aa69bcca0c1cc9962a547833f123bc675a82d828032` |
| `kaeru-0.3.0-windows-x64-portable.zip` | `2de99887e7abdb36d55fbd6efaa107e321d3dc3795e5731f2b820425a3c787e1` |

The CLI reports `0.3.0` via `--version`; `kaeru.exe` carries
`FileVersion`/`ProductVersion` `0.3.0`, and the installer carries
`ProductVersion` `0.3.0`. `kaeru-cli.exe` has no Windows version resource.
The packages and binaries are unsigned.

## Validation matrix

| Area | Result | Evidence |
| --- | --- | --- |
| Startup and About show `0.3.0` | PASS | `05-about-light.png`, `17-about-update-result.png`; CLI `--version` |
| Main window, light theme, DWM title bar | PASS | `01-main-window.png`, `01-main-window-light.png` |
| Checkbox indicators in dark and light themes | PASS | `03-settings-dark.png`, `04-settings-light.png` |
| Keep Awake on/off | PASS | `cli-validation.txt`, `15-tray-actions.txt`, `06-keep-awake-light-active.png` |
| 15-minute and 2-hour presets | PASS | `cli-validation.txt`: ~898 s and ~7,198 s remaining |
| Tray presets: 15 m, 30 m, 1 h, 2 h, indefinite | PASS | `12-tray-menu-active.png`, `15-tray-actions.txt`, `28-tray-15m.txt`, `cli-validation.txt` |
| Custom duration dialog and start | PASS | `07-custom-duration.png`, `26-custom-duration.txt`: 1 h 30 m default, set to 1 m, active at 59 s |
| Replacement without stacking | PASS | `27-replacement.txt`: 15 m → 2 h → 15 m, each request replaced the previous one |
| Expiry returns to inactive | PASS | `cli-validation.txt` (5 s expiry) and custom-duration run |
| Expiry notification delivery | PASS | `08-notification-center.png`: two "Keep awake ended" notifications |
| Notification sound option on/off and persistence | PASS | `23-settings-persistence.txt`: `sound` survived restart; toggled off then back on in the same profile |
| Notification beep audibility | NOT TESTED | No audio-capture tool available; setting and notification delivery were verified, but "a sound was heard" is not claimed |
| Tray left-click toggle | PASS | `15-tray-actions.txt`: on/off cycles via the registered tray callback |
| Tray right-click native menu and status | PASS | `11-tray-menu.png`, `12-tray-menu-active.png`; OFF and ON states, remaining time, enabled/disabled Off item |
| Tray duration, Off, Open, Settings, Quit actions | PASS | `15-tray-actions.txt`, `13-settings-via-tray.png` |
| Settings persistence across restart | PASS | `23-settings-persisted.png`, `23-settings-persistence.txt`: autostart, notifications, sound, expiry, and theme all matched the INI |
| CLI human and JSON output | PASS | `cli-validation.txt`, `19-portable-validation.txt` |
| Second launch forwards and exits | PASS | `25-single-instance-forwarding.txt`: second process exit 0, primary stayed and showed its window |
| Same-version older build is replaced | PASS | `09-same-version-takeover.txt`, `24-test_singleinstance.txt` |
| Re-launching the old build cannot steal back | PASS | `09-same-version-takeover.txt`: old build exited 0, new primary remained |
| Diagnostics and seven capabilities | PASS | `cli-validation.txt`, `19-portable-validation.txt`, `20-installer-lifecycle.txt` |
| `powercfg /requests` observation | BLOCKED | Requires administrator elevation; the app's backend state is verified, the OS request list is not |
| Update check against live GitHub API | PASS | `10-update-checker-live.txt`: `NoReleases` because the only release is a prerelease; `16-update-check-gui.txt` |
| Controlled update outcomes | PASS | `24-test_updates.txt`: NoReleases, UpToDate, UpdateAvailable, Error, malformed payloads, drafts, prereleases |
| GUI presentation of UpToDate / UpdateAvailable / Error | NOT TESTED | No stable release or injected network fault exists to drive those GUI branches; the parser and message cases are unit-tested |
| Portable ZIP extraction and launch | PASS | `19-portable-validation.txt`: clean extraction, deployed Qt plugins, 0.3.0, diagnostics, quit |
| Installer build | PASS | `18-packaging.txt`, Inno Setup 6.7.4 |
| Installer upgrade over the prebuild | PASS | `20-installer-lifecycle.txt`: new hashes, shortcut and Run value preserved |
| Installer uninstall | PASS | `20-installer-lifecycle.txt`: install directory and shortcut removed, settings preserved |
| Reinstall and autostart restore | PASS | `20-installer-lifecycle.txt`: final build installed; owner's Run value restored exactly |
| Windows 10 x64 | NOT TESTED | No Windows 10 machine available |
| Modern Standby and real sleep/resume | NOT TESTED | No suitable hardware; suspend/resume capability is reported but not exercised |
| Signed installer and binaries | NOT TESTED | No signing certificate; the packages are unsigned |

## Same-version takeover correction

The installed 0.3.0 prebuild predates the explicit `__version__` control
command. Its version is discovered through the compatibility fallback
`status --json`. During validation, starting the rebuilt 0.3.0 over that
prebuild exited 0 while the old process remained primary, because both binaries
reported the same version.

The correction identifies the legacy protocol only from the exact unknown-command
response and then allows a same-version takeover:

- `SingleInstance::runningVersionIsLegacy()` defaults to `false`, so Linux and
  other platforms are unchanged.
- `WindowsSingleInstance::runningVersion()` sets the marker only when the
  `__version__` probe receives `ok=false`, exit code 2 and the exact
  `ERROR: unknown command '__version__'` text. Connection failures, timeouts,
  malformed replies and other command errors do not set it.
- The `status --json` fallback may still recover a version from a legacy
  process, but a successful fallback does not itself mark the process legacy.
- `takeOverIfOutdated()` still leaves a modern same-version instance alone, but
  asks a recognized same-version legacy instance to quit and takes over.
- `test_singleinstance` adds `takesOverSameVersionLegacyBuild`, exact-reply
  classifier cases, and transport-failure/fallback separation tests; it keeps
  the existing same-version/unknown-version guards.

Live evidence: the installed prebuild (SHA-256
`ea4fba18b9c4f1fc9feb92bada9a1b474f50c930824f370614ab58f5118ad463`)
was replaced by the new build
(`dc47448c3599282775f17e7dfa31cc266de72df7a8d973d4330b35d3356d8b1e`);
re-launching the prebuild then exited without stealing the lock. See
`09-same-version-takeover.txt`.

## Packaging and installation lifecycle

`scripts/build-installer.ps1 -BuildDir build-stageb` staged the portable tree,
ran `windeployqt`, created the ZIP, compiled the installer, and generated
`SHA256SUMS.txt`. The artifacts were copied into `windows-final`; the prebuild
folder was left untouched.

The installer was exercised on the existing per-user installation:

1. **Upgrade:** silent install over the prebuild replaced both executables,
   kept the Start Menu shortcut, kept the autostart Run value, and left the real
   settings INI byte-identical.
2. **Installed smoke test:** the installed binaries ran with a disposable
   `KAERU_TEST_HOME`, reported 0.3.0, listed all seven capabilities, and quit
   cleanly.
3. **Uninstall:** the install directory, shortcut, uninstall registration, and
   the installation's own autostart value were removed. The real settings file
   remained byte-identical.
4. **Reinstall:** the final build was installed again, and the owner's exact
   Run value was restored. No Kaeru process was left running.

The real settings file was compared by SHA-256 only; its contents were not
read or logged. The complete before/after record is
`20-installer-lifecycle.txt`.

## Not tested or blocked

- **Windows 10 x64:** no machine available.
- **Modern Standby, battery behavior, and real suspend/resume:** no suitable
  hardware or controlled sleep session. The power monitor reports
  `WM_POWERBROADCAST + RegisterSuspendResumeNotification` as available, but
  that is a capability report, not a suspend test.
- **Administrator `powercfg /requests`:** elevation is unavailable in this
  session. The app reports `windows-power-request` bindings, but the OS-level
  request list was not inspected.
- **Notification beep audibility:** delivery reached Notification Center; the
  audible component was not captured.
- **GUI update branches other than NoReleases:** the live repository has only a
  prerelease, and the GUI has no fault-injection hook. Parser outcomes are
  covered by `test_updates`.
- **Signed artifacts:** the installer and executables are unsigned. SmartScreen
  behavior for an interactive user was therefore not exercised.
- **Native WinRT toast notifications:** not implemented; Kaeru uses tray
  notifications. This is unchanged from 0.3.0.
- **Tray input method:** the shell's tray callback (`NIN_SELECT` and the
  right-click context message) was delivered to the app's registered tray
  window while the owner's desktop was in use; the resulting native menu and
  state changes were observed through UI Automation. This exercises the real
  runtime path, but it is not a physical mouse click on the taskbar.

## Evidence index

All files are in `dist/0.3.0/windows-final/evidence/`:

- `01-main-window*.png`, `03-settings-dark.png`, `04-settings-light.png`,
  `05-about-light.png`, `06-keep-awake-light-active.png`
- `07-custom-duration.png`, `26-custom-duration.txt`
- `08-notification-center.png`
- `09-same-version-takeover.txt`
- `10-update-checker-live.txt`, `16-update-check-gui.txt`,
  `17-about-update-result.png`
- `11-tray-menu.png`, `12-tray-menu-active.png`, `15-tray-actions.txt`,
  `28-tray-15m.txt`
- `13-settings-via-tray.png`, `23-settings-persisted.png`,
  `23-settings-persistence.txt`
- `18-packaging.txt`, `19-portable-validation.txt`
- `20-installer-lifecycle.txt`
- `22-environment.txt`
- `24-targeted-tests.txt`, `24-test_updates.txt`,
  `24-test_singleinstance.txt`
- `25-single-instance-forwarding.txt`
- `27-replacement.txt`
- `cli-validation.txt`

## Reproduce

```powershell
# Build and test (Release, Ninja)
cmake -S . -B build-stageb -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=<Qt>/6.8.3/mingw_64
cmake --build build-stageb
ctest --test-dir build-stageb --output-on-failure

# Package into dist (then copy the three artifacts into windows-final)
powershell -ExecutionPolicy Bypass -File scripts/build-installer.ps1 `
  -BuildDir build-stageb -QtBin <Qt>/6.8.3/mingw_64/bin
```

Runtime checks must use a disposable `KAERU_TEST_HOME`; do not point a test
instance at the real profile. The autostart tests additionally require scratch
`KAERU_AUTOSTART_RUN_KEY` / `KAERU_AUTOSTART_APPROVED_KEY` values.

## Windows 0.3.2 validation (16 December 2026)

This is the verification pass recorded for the current stable release. It is a
build/test and runtime verification pass during documentation preparation; it
is not a re-run of the full Windows installer/portable lifecycle.

### Environment

| Item | Value |
| --- | --- |
| Operating system | Windows 11 x64 |
| Display | 3840×2160 physical display at 200% scaling (single display) |
| Source | `53a6e9bee47acdd1867e14223d2e41e8c471858d` (`v0.3.2`) |
| Qt / compiler | Qt 6.8.3, `mingw_64` / MinGW GCC 13.1.0 |
| Build type / directory | Release / local ignored `build-win-0.3.2-check` |
| Test isolation | disposable `KAERU_TEST_HOME` for CTest |

### Automated tests

```powershell
ctest --test-dir build-win-0.3.2-check --output-on-failure
```

With the Qt 6.8.3 and MinGW runtime `bin` directories on `PATH` and a
disposable `KAERU_TEST_HOME`: **27/27 suites passed** in 9.28 s on
16 December 2026. (A first invocation without the Qt runtime directories on
`PATH` failed to start the test binaries with Windows error `0xc0000135`;
after setting `PATH`, all suites passed.)

### Installed application checks

The per-user installation at `%LOCALAPPDATA%\Programs\Kaeru` was exercised on
the same Windows 11 x64 machine:

- **Version:** `kaeru-cli.exe --version` printed
  `kaeru 0.3.2 (app id io.github.kaeru.Kaeru)`; `kaeru.exe` file
  `ProductVersion` and `FileVersion` resources are `0.3.2`.
- **GUI:** Keep Awake page started a 30-minute session and turned it off;
  navigation across Keep Awake, Screen Saver, and About was exercised; the
  Screen Saver page was used to select built-in screensavers and view their
  options.
- **Fullscreen screensavers:** Neon Horizon and Color Shift started from the
  installed app, covered the 3840×2160 display, and were dismissed with
  Escape. These were manual runs; idle auto-activation is not part of 0.3.2.
- **Recordings:** real captures from this installed app were converted into
  `docs/media/*.gif`. UI recordings were cropped to the Kaeru client area;
  fullscreen recordings cover the display. Settings and Diagnostics were not
  recorded for publication because they can show local paths. No local
  username, desktop, or taskbar content is published.

### Release assets

The local ignored release artifacts were present and their SHA-256 values
matched the recorded sums:

```text
659d90c4e444d205bad758d47985f498dfed8352994560ee9a2537fcb2764b22  kaeru-0.3.2-windows-x64-setup.exe
19f7226c1df7659bce6dac3b2d048e9fbbded82e064677f69a54ac40d3bb2a57  kaeru-0.3.2-windows-x64-portable.zip
```

### Not verified in this 0.3.2 pass

| Area | Status | Detail |
| --- | --- | --- |
| Full 0.3.2 installer/portable lifecycle and 0.3.1-to-0.3.2 upgrade | NOT RE-RUN | The last full lifecycle record is the 0.3.1 validation above. |
| Windows 10 x64 | NOT TESTED | No Windows 10 machine available. |
| Real suspend/resume / Modern Standby | NOT TESTED | No controlled suspend session; platform limits are reported in Diagnostics. |
| Multi-monitor setups | NOT TESTED | Captures and checks used one 3840×2160 display. |
| Audible notification playback | NOT TESTED | Windows requests the standard notification beep when sound is enabled; playback was not independently observed. |
| Signed binaries and installer | NOT TESTED | No signing certificate; Windows packages remain unsigned. |

## Windows 0.3.1 validation (8 December 2026)

Windows 0.3.1 was built and validated on Windows 11 x64 from the committed
source tree at `37681350535398f46a936c29b2b93f366bc1b661`. That tree was
merged to `main` and published as the `v0.3.1` pre-release. The Stage B
sections above remain the historical 0.3.0 record and were not rewritten.

### Environment

| Item | Value |
| --- | --- |
| Operating system | Windows 11 x64 |
| Qt | 6.8.3, `mingw_64` |
| Compiler | MinGW GCC 13.1.0 |
| CMake / generator | 3.30.5 / Ninja 1.12.1 |
| Inno Setup | 6.7.4 |
| Build type | Release |
| Build directory | `build-win-0.3.1-validation` (clean configure) |
| Test isolation | disposable `KAERU_TEST_HOME` profiles and `HKCU\Software\KaeruValidation` scratch autostart keys |

### Build and automated tests

| Check | Result | Detail |
| --- | --- | --- |
| Clean configure and build | PASS | 167/167 steps, 0 errors, 36 warnings |
| Warning breakdown | Accepted | 35 `QDateTime` deprecation warnings, 1 `FARPROC` cast warning |
| Full CTest | PASS | 23/23 suites, 7.91 s |
| Version tests | PASS | 11/11 |
| Single-instance tests | PASS | 9/9 |
| Update-checker tests | PASS | 16/16 |

### Version reporting

All active surfaces reported `0.3.1`: `kaeru-cli.exe --version`, the `status`
and `diagnostics` commands in both human and JSON formats, the GUI About page,
the `kaeru.exe` FileVersion and ProductVersion resources, the installer's
product version, and the portable and installer filenames.

### Runtime and package checks

Evidence paths in this table are relative to the local validation directory
`dist/0.3.1/windows-final/`. They are local validation evidence: `dist/` is
excluded from the public source repository, and the evidence is not included
in the release assets.

| Area | Result | Evidence |
| --- | --- | --- |
| CLI durations (15 m, 2 h, 90 s, 5 s), replacement, manual off, expiry, exit codes 0 and 2 | PASS | `evidence/01-cli/cli-validation.txt` |
| Main window, About, Diagnostics (seven capability rows) and Settings | PASS | `evidence/02-gui/` |
| System, Light and Dark themes render and persist | PASS | `evidence/02-gui/` |
| Autostart toggle writes and removes the scratch Run value; the owner's real value is untouched | PASS | local validation report, section 6; owner baseline |
| Single-instance forwarding and activation; an unknown option exits 2 | PASS | `evidence/04-single-instance/single-instance.txt` |
| Tray left-click toggle, right-click menu, presets, off, Open, Settings and Quit | PASS | `evidence/05-tray/tray-validation.txt` |
| Timed expiry notification delivered to the Windows notification center | PASS | `evidence/06-notifications/` |
| Settings and theme persist across quit and relaunch with `--background --awake-on-login` | PASS | `evidence/07-persistence/restart-persistence.txt` |
| Portable ZIP extracts, runs with deployed Qt, reports 0.3.1 and quits | PASS | `evidence/08-portable/portable.txt` |
| Installer lifecycle: install 0.3.0, upgrade to 0.3.1, launch, uninstall, reinstall, uninstall | PASS | `evidence/09-installer/installer-lifecycle.txt` |
| Owner's 0.3.0 installation, settings, autostart, shortcut and uninstall registration restored and verified by hash | PASS | `evidence/00-pause-restore/`, `evidence/owner-baseline/` |

### Not verified

| Area | Status | Detail |
| --- | --- | --- |
| Windows 10 x64 | NOT TESTED | No Windows 10 machine available. |
| Modern Standby and real suspend/resume | NOT TESTED | No controlled sleep session; capability is reported but not exercised. |
| Administrator `powercfg /requests` | BLOCKED | Requires an elevated prompt. |
| Audible notification sound | NOT TESTED | The notification was delivered; the test machine's volume was muted. |
| Tray tooltip text | NOT VERIFIED | `Shell_NotifyIcon` tooltips are not exposed through UI Automation. |
| Custom-duration dialog | NOT EXERCISED | The menu entry exists; timed durations were validated through the CLI and presets. |
| Live 0.3.0-to-0.3.1 takeover | NOT EXERCISED LIVE | The version-ordering rules are covered by `test_singleinstance` with simulated order. |
| Signed binaries and installer | NOT TESTED | No signing certificate; Authenticode status is `NotSigned`. |
| GUI update-check branches other than the live no-stable-release outcome | NOT EXERCISED | The repository has no published stable release; parser outcomes are covered by `test_updates`. |

### Artifacts and evidence

The published Windows assets are
`kaeru-0.3.1-windows-x64-setup.exe` (SHA-256
`4d9c9cfe6708c490a0d991fa251ba0b176e3d008bdc44bac9c5f33a66271a628`) and
`kaeru-0.3.1-windows-x64-portable.zip` (SHA-256
`f15100b1fa2431a8c09bf858678afeec1cf30b890a063a78439c97d99156a182`).

The complete validation record is the local file
`dist/0.3.1/windows-final/WINDOWS-VALIDATION-REPORT.md`; the screenshots and
logs are under `dist/0.3.1/windows-final/evidence/`. These are local
validation artifacts: they are not tracked in the public source repository and
are not attached to the GitHub release. The public release assets are limited
to the three packages and `SHA256SUMS.txt`.

### Reproduce

```powershell
cmake -S . -B build-win-0.3.1-validation -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=<Qt>/6.8.3/mingw_64 `
  -DCMAKE_CXX_COMPILER=<Qt>/Tools/mingw1310_64/bin/g++.exe `
  -DCMAKE_MAKE_PROGRAM=<Qt>/Tools/Ninja/ninja.exe
cmake --build build-win-0.3.1-validation
ctest --test-dir build-win-0.3.1-validation --output-on-failure
```

Runtime checks must use a disposable `KAERU_TEST_HOME`; do not point a test
instance at a real profile. Autostart checks additionally require scratch
`KAERU_AUTOSTART_RUN_KEY` / `KAERU_AUTOSTART_APPROVED_KEY` values.

## Superseded pre-integration record

The previous Windows record described a 3 December 2026 build from commit
`07413fb` (Qt 6.8.3/MinGW 13.1, 132 steps, 35 warnings, 21/21 tests). Its
packages are preserved in `dist/0.3.0/windows-prebuild/` with these hashes:

```text
ea4fba18b9c4f1fc9feb92bada9a1b474f50c930824f370614ab58f5118ad463  kaeru.exe
41fd9f3d7267823522fb981ebd8cab41980c082c500c157dd6e8de52b72be661  kaeru-cli.exe
76e359fc5db8031a52fe8bf655c38663f521d9d42c9842c860fdf7f892c39b4f  kaeru-0.3.0-windows-x64-setup.exe
6199de64c84dfb67af48ffd113d617d47781333f2b73b435d32d551e26457860  kaeru-0.3.0-windows-x64-portable.zip
```
