# Takt

A minimal, fast **C++20 sheet music editor, engraver, synthesizer, and LaTeX-like music compiler** built with **SDL3**, **Dear ImGui (docking)**, and [nobcpp](https://github.com/FelixKimmerle/nobcpp).

Edit sheet music visually with mouse and keyboard, or write it directly in the human-readable `.takt` text format (in-app or in Helix with full Tree-sitter + LSP support) and export crisp **PDF**, **SVG**, **PNG**, **JPG**, and **MP3** scores.

### Visual Mode (Light & Dark)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/visual_dark.png">
  <img alt="Takt Visual Mode" src="docs/screenshots/visual_light.png" width="900">
</picture>

### Simple (`.takt`) Source Mode (LaTeX-like Live Preview)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/simple_dark.png">
  <img alt="Takt Simple Source Mode" src="docs/screenshots/simple_light.png" width="900">
</picture>

### Engraved Output (`examples/nocturne.takt`)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/nocturne_dark.png">
  <img alt="Exported Sheet Music" src="docs/screenshots/nocturne_light.png" width="520">
</picture>

---

## Highlights

- **Visual & Source Modes:**
  - **Visual Mode:** Large high-DPI sheet viewport with mouse clicking, vertical pitch dragging, hover ghost-note preview, right-click context menus, full keyboard editing, undo/redo, and dockable Palette & Inspector panels.
  - **Simple (`.takt`) Mode:** Analogous to LaTeX / [FeX](https://github.com/FelixKimmerle/FeX): write human-readable `.takt` notation with live syntax highlighting, line numbers, hover pitch/Hz tooltips, and instant sheet engraving.
  - **Studio Mode:** Dock Sheet, Palette, Inspector, and `.takt` Source freely.
- **Minimal UI & Performance:** Libadwaita / Apple-inspired Light & Dark themes (dark mode also renders the score on dark paper, so nothing flashes white), toggleable VSync, and event-driven idle power-saving (~0% CPU/GPU when nothing is moving or playing).
- **Publication-Grade Engraving:** Embedded **Bravura** (SMuFL) music font + **DejaVu** typography. Supports treble/bass/alto/tenor clefs, arbitrary fractional time signatures (`4/4`, `3/4`, `6/8`, `5/4`, `7/8`, `12/8`, ...), all 15 major & minor key signatures, accidentals (`#`, `##`, `b`, `bb`, `=`), automatic sloped beaming, chords (accords), triplets & arbitrary `p:q` tuplets, ties, slurs, rests, dynamics (`pp`–`ff`), articulations (staccato, accent, tenuto, fermata), UTF-8 **lyrics** with automatic syllable hyphenation & lyric-aware spacing, and multi-staff / grand-staff scores.
- **Exports:**
  - **PDF:** pure C++ multi-page vector PDF 1.4 with vector glyph outlines
  - **SVG:** self-contained vector SVG with glyph outlines (zero font dependency; exports one file per page by default or `--stitch` for a single file)
  - **PNG & JPG:** antialiased CPU rasterizer with configurable DPI, JPG quality, dark paper, optional transparency, and per-page multi-page export (`-1.png`, `-2.png`, ...; optional `--stitch`)
  - **MP3:** offline audio rendering from the built-in synthesizer via statically linked `shine` (zero external runtime dependencies, configurable bitrate & sample rate)
  - **`.takt`:** lossless, human-readable text format
- **Built-in Synthesizer:** Polyphonic SDL3 audio playback with live playhead sweep, active-note highlighting across all staves, instant pitch preview while editing, and extensible `InstrumentProfile` presets (`Piano`, `Electric Piano`, `Organ`, `Plucked`, `Harpsichord`, `Soft Sine`).
- **Helix / Editor Support:** Native C++ LSP server (`takt_lsp`), Tree-sitter grammar (`takt.so` / `takt.dll` + highlight/indent/textobject queries), and automatic live reload in Takt whenever the `.takt` file is saved externally.

---

## Download (Prebuilt Releases)

Prebuilt bundles for **Linux (`x86_64`, glibc 2.28+)** and **Windows (`x64`)** are published on the [GitHub Releases](https://github.com/FelixKimmerle/Takt/releases) page on every `v*` tag. Each archive contains:
- `takt` / `takt.exe`: desktop editor
- `takt_cli` / `takt_cli.exe`: command-line compiler
- `takt_lsp` / `takt_lsp.exe`: Language Server Protocol server
- `takt.so` / `takt.dll` + `editors/`: Tree-sitter grammar, Helix queries and config, and `install_helix.sh` (Linux) to set it all up
- `README.md` + `docs/screenshots/`: this README with its images
- `examples/`: sample `.takt` scores
- `licenses/` + `nobcpp.lock`: full license texts for all bundled libraries and embedded fonts, plus exact pinned upstream commits (including `shine` for LGPL relinking)
- `install.sh` + `share/` (Linux only): run `./install.sh` from the unpacked folder to add Takt to your application menu with its icon and register `.takt` files (`./install.sh --uninstall` removes it)

---

## Build from Source

Requires a C++20 compiler, `git`, `cmake`, and `curl` (+ `unzip`/`tar` on Linux). All dependencies (**SDL3**, **Dear ImGui docking**, **stb**, **Bravura**, **DejaVu**) are fetched and pinned automatically via `nobcpp`.

### Linux

Install X11/Wayland/audio development headers (needed to compile SDL3; SDL3 loads them dynamically at runtime):

```sh
# Ubuntu / Debian
sudo apt-get install g++ cmake ninja-build git curl unzip pkg-config \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxtst-dev \
  libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev libegl-dev \
  libasound2-dev libpulse-dev
```

Bootstrap `nobcpp` once and build:

```sh
c++ -std=c++20 -O2 -o nobcpp nobcpp.cpp    # once; self-rebuilds afterwards
./nobcpp release                           # builds takt, takt_cli, takt_lsp, takt.so, tests
./nobcpp run takt                          # launch desktop editor
./nobcpp run tests                         # run the core tests (see Testing)
```

Useful build flags:
- `./nobcpp --no-gui run tests`: fast core/CLI/LSP/tests build without SDL3/ImGui
- `./nobcpp --no-grammar`: skip compiling the Tree-sitter shared library
- `./nobcpp release --static-runtime`: statically link `libstdc++`/`libgcc` for portable Linux binaries

### Windows (MSVC / Visual Studio `clang-cl`)

From a **Visual Studio Developer PowerShell / Command Prompt** with `git`, `cmake`, and `ninja`:

```powershell
clang-cl /nologo /std:c++20 /EHsc /O2 nobcpp.cpp /Fe:nobcpp.exe
.\nobcpp.exe release
.\build\release\takt.exe
.\build\release\tests.exe
```

*(Standard `cl /nologo /std:c++20 /EHsc /O2 nobcpp.cpp /Fe:nobcpp.exe` also works.)*

---

## Testing

Everything test-related lives in [`tests/`](tests):

| Folder | Suite | What it checks |
| --- | --- | --- |
| `tests/core/` | `tests` | Parser, formatter, serializer, layout and export: golden files, exhaustive pitch/clef/key loops, 1000 random scores round-tripped through text |
| `tests/app/` | `app_tests` | Editor document model: random edit sequences (each step keeps the source valid and its comments; undo/redo restore the text exactly), file-dialog locations, the settings file |
| `tests/gui/` | `gui_tests` | The real editor driven by [Dear ImGui Test Engine](https://github.com/ocornut/imgui_test_engine): theme, modes, click and rubber-band selection, transpose + undo, transport, source panel, View menu, layout at the smallest window, settings saving; every test runs at UI scale 1 and 2 (optional build) |
| `tests/lsp/` | `lsp_e2e.py` | `takt_lsp` over stdio, the way Helix talks to it |
| `tests/fuzz/` | `fuzz_takt` | libFuzzer target for everything that reads `.takt` text, with a seed corpus and dictionary |
| `tests/data/` | | Test cases as files: formatter in/out pairs, parse errors, round-trip regressions, layout goldens |
| `tests/common/` | | Shared test harness and the text contracts used by the core tests and the fuzzer |

### Build and run

```sh
./nobcpp run tests                          # core tests (builds first)
./nobcpp run app_tests                      # editor model tests
./nobcpp --gui-tests run gui_tests          # GUI tests; fetches Dear ImGui Test Engine on first use
python3 tests/lsp/lsp_e2e.py build/debug/takt_lsp
```

`./nobcpp release` builds the same suites into `build/release/`, which is what CI runs. The binaries
find `tests/data` themselves, so they can be started from any directory.

- **Filter by name:** `./build/debug/tests golden`, `./build/debug/gui_tests theme`.
- **Watch the GUI tests:** `./build/debug/gui_tests --visible --slow` (needs a display; by default they
  run offscreen with the dummy audio driver and only draw the frames a test looks at).
- **One UI scale:** `./build/debug/gui_tests --ui-scale 1.5` instead of the default runs at 1 and 2.
- **More random cases:** `TAKT_TEST_SCALE=10 ./build/release/tests` (debug builds run a fifth of the
  release count).
- **Golden files:** after an intended output change, `TAKT_UPDATE_GOLDEN=1 ./build/debug/tests`
  rewrites them; review the diff before committing.
- **New regression test:** drop the `.takt` file into `tests/data/roundtrip/` (must round-trip) or
  `tests/data/parse_errors/` (with an `// expect-error: line:col message` line). No code needed.

### Sanitizers and fuzzing

```sh
./nobcpp asan --gui-tests                   # AddressSanitizer + UBSan build in build/asan/
UBSAN_OPTIONS=halt_on_error=1 ./build/asan/tests && ./build/asan/app_tests && ./build/asan/gui_tests

CXX=clang++ ./nobcpp --fuzz --no-gui         # needs clang; builds build/debug-fuzz/fuzz_takt
mkdir -p /tmp/takt-corpus
UBSAN_OPTIONS=halt_on_error=1 ./build/debug-fuzz/fuzz_takt -dict=tests/fuzz/takt.dict \
    -max_len=4096 -max_total_time=600 /tmp/takt-corpus tests/fuzz/corpus
```

A finding is written as `crash-<hash>` into the current directory; replay it with
`./build/debug-fuzz/fuzz_takt crash-<hash>` and turn it into a file in `tests/data/`.

---

## Usage

### Desktop Editor

```sh
./build/release/takt                       # opens showcase score
./build/release/takt examples/nocturne.takt
./build/release/takt --ui-scale 2          # pretend the screen is set to 200 % (testing)
```

On Windows, `takt.exe` opens without a console window; started from a terminal, it prints its
messages there.

**View menu** (header bar):
- **Dark Theme**, **Dark Paper**
- **Fit Sheet to Width** (`Ctrl+9`), **Reset Sheet Zoom** (`Ctrl+0`)
- **Interface Size** (75 %–250 %, on top of the operating system's display scale; limited so the
  window stays at least 1024 x 600 units on the current screen). Click the percentage to reset
- **Source Font Size** (also `Ctrl+Plus` / `Ctrl+Minus` in the Source panel)

Theme, paper, interface size, source font size, VSync, idle power-save and live file reload are saved
as you change them in `settings.ini`: `~/.config/takt/` on Linux (`$XDG_CONFIG_HOME`),
`%APPDATA%\Takt\` on Windows and `~/Library/Application Support/Takt/` on macOS. Delete the file to
go back to the defaults.

**Mouse:**
- **Click** a note/rest to select & preview its pitch; **double-click** to jump the playhead there
- **Middle-click** a note to select it and set the playback start without touching it; **click** empty space in a bar to start playback there
- **Drag** across empty space for a rectangle selection; **`Ctrl + Click`** adds or removes single notes. Arrow keys, accidentals, durations, dots, articulations and `Delete` then apply to every selected note as one undo step
- **Drag vertically** on any note (past a small threshold) to change its pitch along staff lines/spaces
- **`Shift + Click`** (or select **Note** / **Chord** / **Rest** tool) to insert on the staff
- **Right-click** for quick accidentals, ties, slurs, chords, triplets, and measure actions
- **`Ctrl + Scroll`** to zoom (`50%`–`300%`); **Middle-drag** to pan

**Keyboard:**
- **`Space`**: Play / Pause · **`Home`**: back to the start · **`Esc`**: clear the multi-selection
- **Stop** in the transport bar returns the playhead to where playback started
- **`Left` / `Right`**: Navigate notes & rests
- **`Up` / `Down`**: Move pitch diatonically (**`Shift + Up/Down`**: chromatic semitone)
- **`A`–`G`**: Insert note (**`Shift + A`–`G`**: stack note into chord)
- **`R`**: Insert rest
- **`1`–`6`**: Duration (`1/1`, `1/2`, `1/4`, `1/8`, `1/16`, `1/32`)
- **`.`**: Toggle dot · **`T`**: Toggle tie · **`Ctrl+3`**: Toggle triplet · **`Ctrl+L`**: Edit lyric (`Enter` advances to next note)
- **`Delete` / `Backspace`**: Delete selected event
- **`Ctrl++` / `Ctrl+-` / `Ctrl+0` / `Ctrl+9`**: Zoom in / out / reset (`125%`) / fit sheet to width, with a small margin (`Ctrl+9` works everywhere; when Source is focused, `Ctrl++`/`-`/`0` change the Source font size)
- **`Ctrl+Z` / `Ctrl+Shift+Z`**: Undo / Redo (one history for visual edits, typing in the source panel and Format) · **`Ctrl+S`**: Save `.takt`

**Source panel (Simple and Studio modes):**
- **Soft Wrap** toggle (**`Alt+Z`**): wrap long lines at the panel width instead of scrolling sideways
- **Format** (**`Ctrl+Shift+F`**): rewrite the source in canonical form (see [Formatting](#formatting))
- **Status** at the end of the toolbar: the measure and staff count, or the first error (click it to scroll the editor to that line)
- **`?`**: syntax reference popover
- **Font size** (View menu, **`Ctrl+Plus`** / **`Ctrl+Minus`** or **`Ctrl + Scroll`** over the panel, 8–32 px): **`Ctrl+0`** resets

### CLI Compiler (`takt_cli`)

Compile `.takt` files directly to vector or raster formats from the terminal:

```sh
./build/release/takt_cli examples/nocturne.takt -o nocturne.pdf
./build/release/takt_cli examples/nocturne.takt -o nocturne.svg
./build/release/takt_cli examples/nocturne.takt -o nocturne.png --dpi 240
./build/release/takt_cli examples/nocturne.takt -o nocturne.jpg --quality 95
./build/release/takt_cli examples/jingle_bells.takt -o jingle_bells.mp3 --bitrate 192
./build/release/takt_cli examples/ode_to_joy.takt --dark --transparent -o ode.png
```

### Formatting

`.takt` files have one canonical layout, applied identically by `takt_cli --format`, the LSP (`:format` in Helix, and on save with `auto-format`) and the **Format** button in the app:

- header lines become `key: value` with the values of a header block aligned
- music tokens are separated by single spaces (`C4/4"Al-"` becomes `C4/4 "Al-"`), with no padding inside chords, tuplets and slurs (`[C4 E4]/2`, `3{C4/8 D4/8 E4/8}`)
- music lines longer than 100 columns wrap after a barline; your own line breaks and all comments are kept
- one blank line separates the header from the music and precedes each `staff:` block

The formatter checks that the formatted text parses to the same music and leaves sources with parse errors untouched.

Editing in the visual sheet view rewrites only the parts of the source that changed: comments, blank lines, your grouping of measures into lines and untouched header lines stay as they are, and undo/redo restores the exact text.

```sh
./build/release/takt_cli --format song.takt            # print formatted source
./build/release/takt_cli --format -i examples/*.takt   # rewrite files in place
./build/release/takt_cli --format --check *.takt       # exit 1 if anything is unformatted (CI)
./build/release/takt_cli --format --width 80 - < song.takt
```

### Helix Editor Integration (Tree-sitter + LSP + Live Preview)

Takt includes a native C++ LSP server (`takt_lsp`: live diagnostics with exact ranges, underfull/overfull measure warnings, note pitch/MIDI/Hz hover, autocomplete, `:format`, document symbols) and a Tree-sitter grammar (`editors/tree-sitter-takt/`).

- **Linux/macOS** (release archive or source checkout):
  ```sh
  ./editors/install_helix.sh              # install or update
  ./editors/install_helix.sh --uninstall  # remove it again
  ```
  From a release archive it uses the prebuilt `takt_lsp` and `takt.so` next to it; in a source checkout it builds them first (`./nobcpp release`). It copies the grammar and queries into `~/.config/helix/runtime/` and adds a marked block to `~/.config/helix/languages.toml` that points at `takt_lsp` by its full path (run it again after moving the folder).
- **Windows** (by hand):
  1. Put `takt_lsp.exe` on your `PATH`.
  2. Copy `takt.dll` into `%AppData%\helix\runtime\grammars\`.
  3. Copy `editors\tree-sitter-takt\queries\*.scm` into `%AppData%\helix\runtime\queries\takt\`.
  4. Merge [editors/helix/languages.toml](editors/helix/languages.toml) into `%AppData%\helix\languages.toml`.

The `.scm` files are Tree-sitter queries that Helix reads alongside the grammar: `highlights.scm` maps syntax nodes to theme colors, `indents.scm` controls auto-indent inside `[...]`, `(...)` and `{...}`, and `textobjects.scm` lets you select a whole chord or tuplet (`maf`), slur (`maa`) or comment (`mac`, `mic`).

Open a `.takt` file in both Helix and Takt for a live preview workflow. Takt watches the file on disk and automatically re-engraves whenever you `:w` in Helix:

```sh
takt examples/nocturne.takt &
helix examples/nocturne.takt
```

---

## The `.takt` Format

```takt
// Comments start with //
title: Nocturne in G
composer: Takt Studio
tempo: 88
time: 3/4
key: G
clef: treble
instrument: piano

staff: Right Hand (clef: treble, instrument: piano)
| \mp (B4/4 D5/4 G5/4) | 3{F#5/8 E5/8 D5/8} B4/4 A4/4 |
| [G4 B4 D5]/2 C5/4 | B4/2~ B4/4 |]

staff: Left Hand (clef: bass, instrument: piano)
| G2/4 [D3 G3 B3]/2 | D2/4 [A2 D3 F#3]/2 |
| E2/4 [B2 E3 G3]/2 | G2/4 [D3 G3]/2 |]
```

| Feature | Syntax |
|---|---|
| Notes & Accidentals | `C4/4`, `F#4/8`, `Bb3/2.`, `F=4/4`, `C##5`, `Dbb4` (octave & duration are sticky) |
| Durations & Dots | `/1`, `/2`, `/4`, `/8`, `/16`, `/32`, dotted `.`, double-dotted `..` |
| Chords (Accords) | `[C4 E4 G4]/2`, `[D4 F#4 A4]/4.` |
| Lyrics | `C4/4 "Al-" D4/4 "le"`, `[G4 B4]/4! "Jin-"` (trailing `-` centers hyphen between syllables; full UTF-8) |
| Rests | `r/4`, `r/8.`, `R` (whole-measure rest) |
| Tuplets | `3{C4/8 D4/8 E4/8}`, `5:4{C4/16 D4/16 E4/16 F4/16 G4/16}` |
| Ties & Slurs | `C4/2~ C4/4` (tie), `(C4/4 D4/4 E4/4)` (slur) |
| Articulations | `!` staccato, `^` accent, `_` tenuto, `@` fermata |
| Dynamics | `\pp`, `\p`, `\mp`, `\mf`, `\f`, `\ff` |
| Barlines | `\|`, `\|\|`, `\|]`, `\|:`, `:\|`, `:\|:` |
| Inline Changes | `@time(6/8)`, `@key(Eb)`, `@clef(bass)`, `@tempo(108)` |

---

## License

Takt is released under the [MIT License](LICENSE), Copyright (c) 2026 Felix Kimmerle.

## Embedded Fonts & Third-Party Licenses

- **[Bravura](https://github.com/steinbergmedia/bravura)** (Steinberg): SIL Open Font License 1.1
- **[DejaVu Fonts](https://github.com/dejavu-fonts/dejavu-fonts)**: Bitstream Vera / DejaVu License
- **[SDL3](https://github.com/libsdl-org/SDL)**: zlib License
- **[Dear ImGui](https://github.com/ocornut/imgui)**: MIT License
- **[Dear ImGui Test Engine](https://github.com/ocornut/imgui_test_engine)** (only in the optional `gui_tests` build, never shipped): Dear ImGui Test Engine License, free for open-source projects
- **[stb](https://github.com/nothings/stb)**: Public Domain / MIT
- **[shine](https://github.com/toots/shine)**: GNU Library General Public License v2.0 or later (LGPL-2.0-or-later); corresponding source is pinned in [nobcpp.lock](nobcpp.lock) and Takt can be rebuilt/relinked against a modified `shine` via `nobcpp`
- **[shine](https://github.com/toots/shine)**: LGPLv2.1
