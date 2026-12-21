# External Editor Integration (LSP & Tree-sitter)

Takt ships a native C++ Language Server (`takt_lsp`) and a Tree-sitter grammar (`takt.so` / `takt.dylib` / `takt.dll`) with queries for Helix (and any editor using Tree-sitter or LSP).

`takt_lsp` provides:
- Live parse diagnostics with exact ranges and underfull/overfull measure warnings
- Hover info for notes (pitch, MIDI number, frequency in Hz)
- Autocomplete for header keys, clefs, dynamics, instruments, and inline directives
- Canonical formatting (`:format`, and format-on-save when `auto-format = true`)
- Document symbols (header fields and staves)

## Helix Setup

### Linux / macOS

Works from both an unpacked release archive (uses the prebuilt `takt_lsp` and grammar next to it) and a source checkout (builds them first via `./nobcpp release`):

```sh
./editors/install_helix.sh              # install or update
./editors/install_helix.sh --uninstall  # remove grammar, queries, and config block
```

The script copies the grammar and `.scm` queries into `$XDG_CONFIG_HOME/helix/runtime/` (default `~/.config/helix/runtime/`) and writes a marked block to `languages.toml` pointing at `takt_lsp` by absolute path. Re-run it if you move the Takt directory.

### Windows

1. Put `takt_lsp.exe` on your `PATH` (or edit the `command` path in `languages.toml`).
2. Copy `takt.dll` into `%AppData%\helix\runtime\grammars\`.
3. Copy `editors\tree-sitter-takt\queries\*.scm` into `%AppData%\helix\runtime\queries\takt\`.
4. Merge [helix/languages.toml](helix/languages.toml) into `%AppData%\helix\languages.toml`.

## Query Files (`.scm`)

The Tree-sitter grammar turns `.takt` text into a syntax tree. The `.scm` files in `editors/tree-sitter-takt/queries/` are Scheme-like S-expression queries that tell Helix how to use that tree:

- `highlights.scm`: maps syntax nodes to theme scopes (header keys, pitches, durations, barlines, lyrics, comments)
- `indents.scm`: auto-indentation inside chords `[...]`, slurs `(...)`, and tuplets `{...}`
- `textobjects.scm`: structural selections for a chord or tuplet (`maf`), slur (`maa`), or comment (`mac`, `mic`)

Takt itself does not load `.scm` files; they are only used by external editors.

## Live Preview with Takt

Takt watches the open `.takt` file on disk and reloads it automatically on save:

```sh
takt examples/nocturne.takt &
helix examples/nocturne.takt
```
