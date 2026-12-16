# Kaeru — Privacy and Data Management

**Principle:** local-first. Kaeru keeps its settings on your machine, has no
accounts or telemetry, does not simulate input activity, and only contacts the
network when you explicitly ask it to check for updates.

## What Kaeru stores

| Data | Location | Purpose |
|---|---|---|
| Settings (Keep Awake duration, screensaver selection and per-screensaver options, theme, notifications, startup preferences, saved window position) | Linux: `$XDG_CONFIG_HOME/kaeru/kaeru.conf`; Windows: `%APPDATA%\Kaeru\kaeru.ini` | Remember app behavior |
| Imported screensaver packages | Linux: `$XDG_DATA_HOME/kaeru/screensavers/<id>/`; Windows: `%LOCALAPPDATA%\Kaeru\screensavers\<id>\` | User-imported data-only package files |
| Autostart entry (only if you enable it) | Linux: `~/.config/autostart/io.github.kaeru.Kaeru.desktop`; Windows: `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` value (with `StartupApproved` state) | Start Kaeru after login |
| Legacy Work Log database (if present from an older version) | Linux: `$XDG_DATA_HOME/kaeru/kaeru.db`; Windows: `%LOCALAPPDATA%\Kaeru\kaeru.db` | Preserved for the non-exposed Work Log/Reports modules; **not opened or written in 0.3.2** |

On Windows the installer places the application in `%LOCALAPPDATA%\Programs\Kaeru`
and does not enable autostart. On Linux the `.deb` installs the binary, desktop
entry, icons, man page, and documentation; package removal preserves user data.

## Network access

Kaeru has no telemetry, analytics, cloud service, or automatic background
network activity. The only runtime network request is the user-initiated
**Check for Updates** action on the **About** page:

- It requests the official GitHub Releases API:
  `https://api.github.com/repos/Emne-Eiji/kaeru/releases?per_page=30`.
- It only compares the installed version with published stable releases and
  reports one of: newer version available (with a link), up to date, no
  published stable release available, or check failed.
- Drafts and pre-releases are ignored. It never downloads or installs packages
  and never claims an update status after a failed or unavailable check.
- Like any request to GitHub, the request exposes your IP address and standard
  HTTP client information to GitHub under GitHub's own policies.

Opening links in About (repository, license, release page) opens them in your
default browser. No other feature contacts the network.

## What Kaeru does not do

- No screenshots, keystroke contents, clipboard capture, URL history, or
  window-title recording.
- No keyboard or mouse input simulation. Keeping the computer awake is never
  treated as user work.
- No changes to global power-management or sleep settings; Kaeru uses temporary
  portal/logind inhibitions on Linux and documented power requests on Windows.
- No reading of files unrelated to Kaeru's own configuration, data, cache, or
  user-selected screensaver package files.
- No automatic download of screensaver packages and no execution of package
  code or scripts. Packages are validated data archives that configure built-in
  renderers, and imported packages are labeled **unverified** because integrity
  checksums do not establish trust.
- No logging of task names, tags, or notes. In 0.3.2 the Focus, Work Log, and
  Reports features are not exposed, and the Work Log database is not opened or
  modified.

## Screensaver package data

You import a package manually from a local `.zip` file using **Screen Saver →
Import…**. After validation (manifest format, renderer allow-list, configuration
ranges, size/path/symlink limits, and SHA-256 checksums), Kaeru installs it
atomically under the data directory shown above. A failed import changes
nothing. Importing an already installed id is refused until the old package is
removed. **Remove** deletes that package's directory and its
`screensavers/<id>` settings. Kaeru never fetches packages from the network.

## Data controls

- **Settings → Data → Delete all Kaeru data…** asks for confirmation twice,
  releases active requests, and deletes only Kaeru's own configuration, data,
  and cache directories. Startup entries are managed separately under
  **Startup**. Deleted data cannot be recovered; restart Kaeru to start fresh.
- **Uninstall:** Linux package removal preserves user configuration and data.
  The Windows uninstaller removes only this installation's startup entry and
  `StartupApproved` state; settings in `%APPDATA%\Kaeru` and local data are
  preserved. You can remove those folders manually if you want to erase them.
- **Legacy database:** if a Work Log database exists from an earlier release,
  it is left untouched because the module is not exposed in 0.3.2. It is a local
  SQLite file and is not encrypted by Kaeru.
- **Diagnostics and IPC:** Diagnostics reports capability/backend state and
  paths, never private task content. Linux IPC is scoped to the user's D-Bus
  session; Windows commands use a same-user local named pipe. On Linux the
  CLI/control methods expose state and actions, not stored private content.

## Limits

Settings and imported packages are ordinary local files under your user
profile. Anyone who can access your logged-in account or read those files can
read them. The update check is the only network path and only runs when you
request it.
