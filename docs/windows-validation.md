# Windows validation record

> **Historical Stage B record (0.3.0).** The sections below describe the
> 0.3.0 builds and the same-version legacy handshake that was used to
> distinguish two 0.3.0 binaries. That handshake was removed in 0.3.1.
> Current single-instance behaviour uses ordinary version ordering; see
> [0.3.1 Windows validation handoff](#031-windows-validation-handoff).
> The Stage B artifacts and hashes remain historical evidence and are not
> 0.3.1 release artifacts.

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

## 0.3.1 Windows validation handoff

Windows 0.3.1 has **not** been built or validated in the Linux workspace.
This section is the handoff for the remote Windows CI run. Do not claim a
Windows build, installer, or runtime result until that run completes.

### Source and toolchain

- Build the exact committed 0.3.1 source tree; the final report records the
  commit ID. Do not build the historical Stage B trees.
- Qt 6.8.3 `mingw_64`, MinGW GCC 13.1.0, CMake 3.30.5, Ninja 1.12.1 and
  Inno Setup 6.7.4.
- Clean Release configure and build, for example:

```powershell
cmake -S . -B build-0.3.1 -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=<Qt>/6.8.3/mingw_64 `
  -DCMAKE_CXX_COMPILER=<Qt>/Tools/mingw1310_64/bin/g++.exe `
  -DCMAKE_MAKE_PROGRAM=<Qt>/Tools/Ninja/ninja.exe
cmake --build build-0.3.1
ctest --test-dir build-0.3.1 --output-on-failure
```

Expected Windows suite count is 23 (22 shared suites plus `test_autostart`).
Run `test_version`, `test_singleinstance` and `test_updates` explicitly as the
focused checks.

### Version reporting

All of these must report `0.3.1`:

- `kaeru-cli.exe --version`;
- `kaeru-cli.exe status --json` (`version` field) and human `status`;
- `kaeru-cli.exe diagnostics --json` and human `diagnostics`;
- the GUI About page;
- `kaeru.exe` FileVersion and ProductVersion resources;
- the installer's displayed product version;
- portable and installer filenames (`0.3.1`).

### Single-instance ordering

Use disposable `KAERU_TEST_HOME` profiles and confirm the three rules from
`docs/testing.md`: older running version replaced by 0.3.1, same version
forwards activation, and an older launch does not displace a newer primary.

A historical 0.3.0 binary can be used as the **running** older instance: start
it first, then launch 0.3.1 and verify that 0.3.0 exits and 0.3.1 becomes
primary. The historical binary still contains its own older takeover logic, so
do not use it as the newly launched actor for the third rule; that rule is
covered by `test_singleinstance` with simulated version order. Record exactly
which binary acted as primary and which as the second launch.

### Packaging and artifacts

- Package with `scripts/build-installer.ps1` and `scripts/deploy-windows.ps1`.
- Put new artifacts only under `dist/0.3.1/windows-final/`; record SHA-256
  sums and a report that clearly labels them as 0.3.1 release candidates.
- Do not modify or delete `dist/0.3.0/windows-final/`,
  `dist/0.3.0/windows-prebuild/`, the published `v0.2.0-3` release, or any
  existing checksums and logs.
- Preserve the manual desktop checks for tray interaction, Keep Awake
  presets/custom durations/expiry, settings and autostart, diagnostics,
  update-checker outcomes, themes and platform adapters.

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
