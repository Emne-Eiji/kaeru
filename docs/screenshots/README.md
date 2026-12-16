# Screenshot and GIF provenance

This directory and [`docs/media/`](../media/) contain genuine captures of
Kaeru. No mockups, synthetic UI, or generated footage are used.

## Current 0.3.2 demonstrations (`docs/media/`)

The following GIFs were captured from the installed **Kaeru 0.3.2** Windows app
(`kaeru 0.3.2 (app id io.github.kaeru.Kaeru)`) on Windows 11 x64 with a
3840×2160 display at 200% scaling. The UI was recorded at 1× scale for
readability. UI captures show only the Kaeru window client area (cropped to
1254×728, excluding the desktop, taskbar, and notification area) and were
scaled to 1000×580. Fullscreen saver captures record the full 3840×2160
display only while the frameless saver covers it, and were scaled to 960×540.
No audio is included, and the mouse cursor is not drawn.

| File | Shows | Dimensions | Duration / frames |
|---|---|---|---|
| `keep-awake-workflow.gif` | Keep Awake off → 30 minutes active → Turn off | 1000×580 | 6.83 s / 82 frames |
| `application-navigation.gif` | Sidebar navigation: Keep Awake → Screen Saver → About → Keep Awake | 1000×580 | 6.16 s / 74 frames |
| `screensaver-management.gif` | Screen Saver page: selecting Neon Horizon, Color Shift, and Black Screen; scrolling customization options | 1000×580 | 9.0 s / 108 frames |
| `neon-horizon.gif` | Fullscreen Neon Horizon run (real installed app, single display) | 960×540 | 10.0 s / 100 frames |
| `color-shift.gif` | Fullscreen Color Shift run (real installed app, single display) | 960×540 | 8.8 s / 88 frames |

Capture notes:

- These GIFs are palette-reduced conversions of real screen recordings. They
  are manual demonstrations for the README; they do not imply idle
  auto-activation. Screensavers in 0.3.2 are started manually with **Run**.
- UI recordings stay inside the Kaeru window. Settings and Diagnostics pages
  were deliberately not included in published recordings or docs because those
  pages can display local paths. No local username or desktop/taskbar content
  is published.
- Fullscreen saver recordings cover the complete physical display while the
  frameless saver is running. Escape dismisses the saver as shown by the real
  app behavior; the recordings were captured on one display, so multi-monitor
  behavior is not demonstrated.
- The recordings were made during documentation preparation and were not
  altered to add or remove UI state.

## Historical Linux screenshots (`docs/screenshots/`)

The PNG files in this directory are unmodified crops of genuine Kaeru windows
and tray menus captured from the installed **0.2.0-3** application on the
Pop!_OS 22.04 / GNOME 42 / X11 validation machine. They are historical
materials for the 0.2.0-3 era and do not show the 0.3.2 Screen Saver page or
newer UI; they are no longer used in the current README.

- `main-window.png` — Keep Awake page, dark theme (0.2.0-3)
- `tray-menu.png` — compact tray menu with `Kaeru: ON` (0.2.0-3)
- `tray-durations.png` — expanded duration submenu including `Custom…` (0.2.0-3)
- `about.png` — About page with the original frog artwork (0.2.0-3)

The frog artwork itself is referenced directly from `resources/icons/frog/png/`
and is never regenerated or recolored here.
