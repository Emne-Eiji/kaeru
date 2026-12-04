# Windows validation record

## Evidence status

This file separates evidence recorded in the repository from owner-reported
experience. It does not claim that the integrated 0.3.0 tree was rebuilt on
Windows during the consolidation pass.

### Recorded Windows build (pre-integration source)

The existing Windows build directory and release artifacts were produced on
3 December 2026 from the Windows port commit `07413fb`.

- Build type: Release
- Generator: Ninja
- Compiler: MinGW GCC 13.1
- Qt: 6.8.3, MinGW 64-bit
- Build: successful, 132 steps
- Warnings: 35 `QDateTime` deprecation warnings
- CTest: 21/21 passed
- Test timestamp: 3 December 2026, 01:12 Eastern

Artifact hashes:

```text
ea4fba18b9c4f1fc9feb92bada9a1b474f50c930824f370614ab58f5118ad463  kaeru.exe
41fd9f3d7267823522fb981ebd8cab41980c082c500c157dd6e8de52b72be661  kaeru-cli.exe
76e359fc5db8031a52fe8bf655c38663f521d9d42c9842c860fdf7f892c39b4f  kaeru-0.3.0-windows-x64-setup.exe
6199de64c84dfb67af48ffd113d617d47781333f2b73b435d32d551e26457860  kaeru-0.3.0-windows-x64-portable.zip
```

The executable’s Windows `FileVersion` and `ProductVersion` resources report
`0.3.0`. The binaries are unsigned.

### Owner-reported Windows 11 use

The product owner reports that the Windows application is used daily on
Windows 11. This is accepted as owner-reported experience, not independently
reproduced evidence from the Pop!_OS validation machine.

## What is not verified

- The integrated 0.3.0 source was not rebuilt on Windows during Phase 2; the
  available Windows toolchain under `_tools/` contains Windows executables and
  cannot run on the Linux validation host.
- Windows 10 x64.
- Real suspend/resume and `powercfg /requests` behaviour after the integration
  changes.
- Windows tray, installer, upgrade/uninstall, and notification-sound behaviour
  after the integration changes.
- Native WinRT toast notifications (not implemented; tray notifications are
  used).

## Required Windows 11 verification before publication

1. Reconfigure `build-win` from the canonical path with Qt 6.8.3/MinGW 13.1.
2. Build a clean Release tree and run `ctest --test-dir build-win --output-on-failure`.
3. Run the GUI from the built tree and check:
   - tray icon appears and the overflow hint is accurate;
   - left-click toggles with the last duration;
   - right-click menu contains status, Turn Keep Awake off, durations, Custom,
     Open, Settings, and Quit;
   - timed, indefinite, custom, replacement, expiry, and OFF/ON persistence;
   - theme switching and the DWM title bar;
   - About version `0.3.0` and platform-correct acknowledgements;
   - Settings autostart state, repair action, and notification sound option.
4. Verify `powercfg /requests` shows Kaeru while active and clears on OFF,
   expiry, and quit.
5. Rebuild the portable ZIP and installer, verify their SHA-256 sums, and test
   install/upgrade/uninstall and the Start Menu shortcut.
6. Record actual results here; do not mark an item verified without evidence.