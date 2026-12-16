# Kaeru — Agent Notes

This file is for agents working on Kaeru. Public product documentation is
`README.md`, `README-Windows.md`, and `docs/`; the current stable release is
0.3.2.

- Authoritative current docs: `README.md`, `README-Windows.md`,
  `docs/architecture.md`, `docs/testing.md`, `docs/privacy.md`,
  `docs/screensaver-packages.md`, `docs/windows-validation.md`, and
  `docs/decisions/*`. Historical documents are labeled as such in their files
  (including `PROJECT_SPEC.md`, `docs/handoff/*`, and the 0.2.0/0.1.1 evidence
  records); do not treat them as current requirements.
- Stack floor: Qt 6.2 on Linux (Pop!_OS 22.04 dev machine); the Windows build
  requires Qt 6.5+ for `QStyleHints` per ADR-009. Do not use newer Qt APIs in
  shared code without an ADR.
- Scope: 0.3.2 exposes Keep Awake, Screen Saver, Settings, Diagnostics, and
  About. Focus, Work Log, and Reports source and tests are preserved but not
  exposed in the GUI/CLI; the Work Log database must not be opened or written.
- Architecture rules: core has no GUI/DBus/SQL dependencies; platform adapters
  behind interfaces; all user commands go through `CommandRouter`.
- Never synthesize input activity; never log private content (tasks/tags/notes
  or local paths in published captures); never fabricate test results; label
  capabilities and platform limitations accurately.
- Tests must run in an isolated data home (`KAERU_TEST_HOME`) and never touch
  the user's real data.
- Keep the build green at each commit; keep commits small and logical.
- Packaging: `debian/` only via debhelper; no network in maintainer scripts;
  user data preserved on removal. The Linux build statically links vendored
  QuaZip 1.4 sources (`third_party/quazip/`, ADR-010); keep
  `THIRD_PARTY_NOTICES.md` accurate.
- App ID: `io.github.kaeru.Kaeru` (single constant `KAERU_APP_ID`).
