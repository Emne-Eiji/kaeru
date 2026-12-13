# Kaeru screensaver packages (format v1)

Declarative, data-only screensaver packages for Kaeru. A package can only
*configure* a renderer that already exists built into Kaeru — it can never
supply executable code, scripts, shell commands, or dynamic libraries.

A future separate public repository will publish packages built to this
format; Kaeru itself never downloads packages automatically. Users import
a `.zip` file manually via **Screen Saver > Import…**.

## Archive layout

```text
<package>.zip
├── manifest.json      (required, at archive root)
├── preview.png        (required, at archive root, ≤512×512)
└── resources/         (optional; e.g. resources/palette.json)
```

No wrapping folder, no absolute paths, no `..` components, no symlinks,
no duplicate entries, no executable file types. Limits: archive ≤5 MiB,
each file ≤2 MiB, ≤16 MiB extracted total, ≤64 entries.

## Manifest

```json
{
  "format": "kaeru-screensaver",
  "formatVersion": 1,
  "id": "org.example.sunset-shift",
  "name": "Sunset Shift",
  "description": "Warm colours only, slow crossfades.",
  "version": "1.0.0",
  "author": "Example Author",
  "license": "CC0-1.0",
  "homepage": "https://example.invalid/sunset-shift",
  "renderer": "color-shift",
  "minKaeruVersion": "0.3.1",
  "preview": "preview.png",
  "config": { "holdSeconds": 8, "excludedColors": ["blue", "violet"] },
  "resources": { "palette": "resources/palette.json" },
  "sha256": {
    "preview.png": "<hex sha256 of preview.png>",
    "resources/palette.json": "<hex sha256 of the file>"
  }
}
```

Rules enforced at import:

- `id`: `[a-z0-9][a-z0-9._-]*`, 3–70 chars; must not equal a built-in
  renderer id (`neon-horizon`, `color-shift`, `black-screen`).
- `renderer`: must be one of the built-in allow-listed renderer ids.
- `minKaeruVersion`: dotted numeric; import is refused when Kaeru is older.
- `config`: keys must exist in that renderer’s settings schema, values
  must be in range/on-list. Invalid configurations are rejected, except
  that an all-colours-excluded Color Shift config repairs to all-eligible.
- `sha256`: must list **every** file except `manifest.json` itself, with
  matching digests. Extra or missing entries are rejected.
- `resources` values must be safe paths under `resources/`; image
  resources must decode within 2048×2048 / 4 MP; JSON resources must parse.
- Installation is atomic (staging directory + rename). A failed import
  changes nothing. Re-importing an installed id is refused — remove the
  old package first. Removal deletes only that package’s directory and
  its `screensavers/<id>` settings.

Integrity is not trust: a matching SHA-256 proves the files match the
manifest, nothing more. Kaeru shows imported packages as **unverified**
and never fetches packages from the network.
