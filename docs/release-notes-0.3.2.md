# Kaeru 0.3.2 — First Stable Release

**Status:** accepted by the Product Owner for publication as the first stable
release. The previously published 0.3.1 pre-release remains unchanged as
historical material.

Kaeru 0.3.2 is the first stable cross-platform release for Linux amd64 and
Windows x64. Both platforms use the same application version, shared
Keep Awake core, and native platform adapters.

## Highlights

- **Cross-platform screensavers:** Neon Horizon, Color Shift, and
  Black Screen, with a live preview that only runs while visible, a
  fullscreen host on every display sharing one start epoch, keyboard/mouse
  dismissal with a short grace period, and stop-on-suspend without
  auto-restart. Screensavers never acquire or release Keep Awake
  inhibitions.
- **Neon Horizon:** autonomous pixel-road drive with deterministic
  240-second day/night cycle, curve-following camera, natural starfield
  and crescent moon, and binary headlight switching (on from night level
  0.5) with road-following beams. Currently uses original in-code
  placeholder artwork; final commissioned artwork is pending.
- **Color Shift:** fixed 12-colour catalogue, exclusion-first palette
  (at least one colour always remains enabled), hold 1–60 s, crossfade /
  fade-through-black / cut transitions (0–5 s), random (no immediate
  repeat) or sequential order. Pure solid colours only.
- **Black Screen:** pure black, no controls or timer.
- **Secure package import:** data-only ZIP screensaver packages
  (`manifest.json`, `preview.png`, optional `resources/`) validated
  against a compile-time renderer allow-list with SHA-256 integrity,
  size/path/symlink limits, and atomic install with rollback. Packages
  can never supply executable code. See `docs/screensaver-packages.md`.
- Single-instance upgrades use ordinary semantic version ordering: a newer
  build replaces an older running instance, the same version forwards
  activation, and an older launch never displaces a newer primary.
- Linux retains the accepted 0.2.0-3 tray behaviour (menu-based GNOME
  interaction, `Kaeru` duration submenu, no redundant tray off action);
  Windows keeps its native left-click toggle and off action. Focus Timer,
  Work Log, and Reports remain deferred.

## Install

Linux amd64:

```bash
sudo apt install ./kaeru_0.3.2_amd64.deb
```

Windows x64: download `kaeru-0.3.2-windows-x64-setup.exe` (per-user
installer, no elevation) or `kaeru-0.3.2-windows-x64-portable.zip`.
Windows binaries are unsigned; SmartScreen warnings are expected.
See `docs/screenshots/README.md` for the provenance of the 0.3.2 demo GIFs in
`docs/media/`.

## Validation status

- Linux (Pop!_OS 22.04, Qt 6.2.4, X11): native Release build and the full
  automated suite pass; the Debian package is lintian-clean and installs
  successfully, reporting `kaeru 0.3.2`. Full package removal/reinstall
  lifecycle and independent GUI/tray re-validation are not recorded.
- Windows 11 x64: native Release build and the full automated suite
  (27/27) pass; the suite was re-run on 16 December 2026 from the local
  Release build with an isolated test home. Installed 0.3.2 CLI/version
  reporting, GUI navigation, and fullscreen screensaver runs were exercised
  on Windows 11 x64 during documentation preparation, and release package
  checksums match the local release artifacts. See
  `docs/windows-validation.md` for the 0.3.2 verification record; the last
  full Windows installer/portable lifecycle pass recorded there is 0.3.1.
- Not verified: Windows 10, Ubuntu 24.04, Wayland, other desktop/tray
  hosts, real suspend/resume behaviour with a physical suspend cycle,
  multi-monitor on this machine, full 0.3.2 Windows installer/portable
  lifecycle re-run, and audible notification output on every environment.

## Compatibility notes

- Linux/GNOME left-click opens the tray menu; the interactive
  `Kaeru: ON/OFF` item is the accepted toggle.
- Windows display-only mode is delivered as system + display.
- Windows Modern Standby may end a power request while on battery;
  Diagnostics reports that limitation.
- Native WinRT toasts are not implemented; Windows uses tray
  notifications and the standard notification beep when sound is enabled.
- Neon Horizon placeholder artwork is development artwork with documented
  provenance (`THIRD_PARTY_NOTICES.md`); final artwork is a separate task.
