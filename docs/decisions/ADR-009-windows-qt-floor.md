# ADR-009: Qt 6.5 floor for the Windows theme adapter

- Status: Accepted (Windows platform release 0.3.0)
- Date: 2026-12-03
- Supersedes: none
- Scope: Windows build only

## Context

Kaeru's Linux build targets Qt 6.2, the version available on the Pop!_OS 22.04
development machine. The Windows platform adapter needs to follow the system
light/dark preference and react to changes while the app is running.

Qt 6.2 has no public colour-scheme API. The Windows report recommends
`QStyleHints::colorScheme()` and `colorSchemeChanged`, which Qt introduced in
6.5. Reimplementing the Windows personalisation watcher with raw
`WM_SETTINGCHANGE`/registry polling would add platform code and a second source
of truth for a detail Qt already handles.

## Decision

The Windows build requires **Qt 6.5 or newer**. It is built and shipped with
Qt 6.8.3 (MinGW 13.1). The Linux build keeps the Qt 6.2 floor and does not
compile the Windows theme adapter.

CMake fails early with a clear message when a Windows build is configured with
Qt older than 6.5.

## Consequences

- Windows and Linux remain separate platform targets; the shared code stays
  compatible with Qt 6.2.
- The Windows theme follows Windows Settings without extra registry code.
- A future Linux upgrade to Qt 6.5+ can remove the split, but is not required.
- Documentation states the Windows floor explicitly so packagers are not
  surprised.

## Alternatives considered

- **Registry polling on Qt 6.2:** duplicates Qt's implementation, needs a
  hidden message window, and risks disagreeing with Qt's palette.
- **Freeze the theme at startup on Qt 6.2:** silently wrong after the user
  switches Windows apps to dark mode.
- **Raise the whole project to Qt 6.5:** breaks the documented Linux
  development floor for a Windows-only need.
