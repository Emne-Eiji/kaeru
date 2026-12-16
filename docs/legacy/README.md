# Legacy materials archive

The recoverable legacy materials from the original Linux workspace are kept in
the repository-local `archive/` directory when present. That directory is
intentionally ignored by Git because it contains historical packages and
generated evidence, not current source; it is not part of a clone and is not
required to build or use Kaeru 0.3.2.

Contents when the local archive is present:

- `archive/frog-icons-source/` — original `frog_icons/` source, previews, lab
  page, and generator.
- `archive/documentation-packages/` — `Kaeru_Documentation_Package_v0.1.0`
  and `v0.1.1`.
- `archive/linux-release-artifacts/` — historical Debian `.deb`, `.ddeb`,
  `.buildinfo`, and `.changes` files from 0.1.1 through 0.2.0-3.
- `archive/linux-dist/` — the checked-in Linux `dist/` evidence, including
  the 0.2.0-3 release checksums and notes.
- `archive/screenshots/` — the original desktop screenshots from the Linux
  workspace.

The published `v0.2.0-3` package remains a historical artifact:

```text
348cf18c79bbaa1ae42502f32d03e4bce9738a40e887af9dcc76e41d71e47062  kaeru_0.2.0-3_amd64.deb
```

The original Linux workspace backup is external to this repository; its
location and checksums are not tracked here. Current release information is in
`README.md` and `docs/release-notes-0.3.2.md`.
