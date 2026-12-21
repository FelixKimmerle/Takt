# Takt

A C++20 sheet music editor, engraver, synthesizer, and CLI compiler built with SDL3, Dear ImGui (docking), and [nobcpp](https://github.com/FelixKimmerle/nobcpp).

Scores are stored in a plain-text `.takt` format. You can edit them visually on the staff or as text (in-app or in an external editor via LSP and Tree-sitter), play them back with the built-in polyphonic synthesizer, and export to PDF, SVG, PNG, JPG, or MP3. Music and text fonts (Bravura SMuFL and DejaVu) are embedded in the binary.

### Platform support & testing

- **Architecture**: `x86_64` (`x64`) only.
- **macOS**: Building and running on macOS might work, but I have never tested it and have no hardware to test it on. Feel free to try it and report back.
- **Tested in CI / releases**:
  - **Linux**: `manylinux_2_28` (`x86_64`, glibc 2.28+), tested on Ubuntu 20.04, Ubuntu 24.04, Debian 12, Rocky Linux 8, Fedora (latest), and Arch Linux (latest); ASan/UBSan and fuzzing on Ubuntu 24.04.
  - **Windows**: `windows-latest` (`x64`, `clang-cl`).

### Visual Mode

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/visual_dark.png">
  <img alt="Takt Visual Mode" src="docs/screenshots/visual_light.png" width="900">
</picture>

### Simple Mode (`.takt` Source + Live Preview)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/simple_dark.png">
  <img alt="Takt Simple Source Mode" src="docs/screenshots/simple_light.png" width="900">
</picture>

### Exported Sheet (`examples/nocturne.takt`)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/nocturne_dark.png">
  <img alt="Exported Sheet Music" src="docs/screenshots/nocturne_light.png" width="520">
</picture>

---

## Components

- **`takt`**: desktop editor with Visual, Simple (split source + sheet), and Studio (dockable Sheet, Palette, Inspector, Source) modes; SDL3 synthesizer with 6 presets (`Piano`, `Electric Piano`, `Organ`, `Plucked`, `Harpsichord`, `Soft Sine`); light/dark UI and dark paper; idle power-saving; automatic reload on external file save.
- **`takt_cli`**: command-line compiler and formatter. Exports multi-page vector PDF 1.4, self-contained SVG (glyph outlines, no font dependencies), CPU-rasterized PNG/JPG (per-page or stitched), and MP3 (via statically linked `shine`).
- **`takt_lsp` + `takt.so`/`takt.dll`**: LSP server and Tree-sitter grammar for external editors. See [editors/README.md](editors/README.md).

## Download

Prebuilt archives for Linux (`x86_64`, glibc 2.28+) and Windows (`x64`) are published on [GitHub Releases](https://github.com/FelixKimmerle/Takt/releases) for every `v*` tag. Each archive contains:

- `takt` / `takt.exe`: desktop editor
- `takt_cli` / `takt_cli.exe`: CLI compiler and formatter
- `takt_lsp` / `takt_lsp.exe`: LSP server
- `takt.so` / `takt.dll` + `editors/`: Tree-sitter grammar, Helix queries and config, `install_helix.sh` (Linux), and [editors/README.md](editors/README.md)
- `README.md` + `docs/screenshots/`: documentation and screenshots
- `examples/`: sample `.takt` scores
- `licenses/` + `nobcpp.lock`: third-party license texts and pinned upstream commits
- `install.sh` + `share/` (Linux only): run `./install.sh` from the unpacked folder to register the desktop launcher, icon, and `.takt` MIME type (`./install.sh --uninstall` removes them)

---

## Usage

### Desktop Editor (`takt`)

```sh
./build/release/takt                       # opens default sample score
./build/release/takt examples/nocturne.takt
./build/release/takt --mode simple --dark examples/ode_to_joy.takt
./build/release/takt --ui-scale 2          # override display scale (testing)
```

Supported flags: `--mode <visual|simple|studio>`, `--dark`, `--dark-paper`, `--ui-scale <factor>`, `--playhead <beat>`, `--screenshot <path.png>`, `--headless`.

On Windows, `takt.exe` is a GUI binary (no console window when launched directly; prints to stdout/stderr when started from a terminal).

**View menu** (header bar):
- **Dark Theme**, **Dark Paper**
- **Fit Sheet to Width** (`Ctrl+9`), **Reset Sheet Zoom** (`Ctrl+0`)
- **Interface Size** (75% to 250%, multiplied by OS display scale; clamped so the window keeps at least 1024 x 600 logical units; click the percentage to reset)
- **Source Font Size** (also `Ctrl+Plus` / `Ctrl+Minus` in the Source panel)

Settings (theme, dark paper, interface size, source font size, VSync, idle power-save, live reload) are saved to `settings.ini`:
- Linux: `$XDG_CONFIG_HOME/takt/settings.ini` (default `~/.config/takt/settings.ini`)
- Windows: `%APPDATA%\Takt\settings.ini`

Delete the file to reset to defaults.

**Mouse:**
- **Click** a note or rest to select and preview its pitch; **double-click** to move the playhead there
- **Middle-click** a note to select it and set the playback start without editing; **click** empty space in a measure to seek there
- **Drag** across empty space for rectangle selection; **`Ctrl+Click`** toggles individual notes. Arrow keys, accidentals, durations, dots, articulations, and `Delete` apply to all selected notes as one undo step
- **Drag vertically** on a note (past a small threshold) to change pitch along staff positions
- **`Shift+Click`** (or select the **Note**, **Chord**, or **Rest** tool) to insert on the staff
- **Right-click** for context actions (accidentals, ties, slurs, chords, tuplets, measures)
- **`Ctrl+Scroll`** to zoom (`50%` to `300%`); **Middle-drag** to pan

**Keyboard:**
- **`Space`**: Play / Pause · **`Home`**: jump to start · **`Esc`**: clear multi-selection
- **Stop** in the transport bar returns the playhead to where playback started
- **`Left` / `Right`**: move between notes and rests (**`Shift+Left/Right`**: move the end of the selected slur)
- **`Up` / `Down`**: move pitch diatonically (**`Shift+Up/Down`**: chromatic semitone)
- **`A`–`G`**: insert note (**`Shift+A`–`G`**: stack note into chord) · **`R`**: insert rest
- **`1`–`6`**: duration (`1/1`, `1/2`, `1/4`, `1/8`, `1/16`, `1/32`)
- **`.`**: toggle dot · **`T`**: toggle tie · **`S`**: toggle slur · **`Ctrl+3`**: toggle triplet · **`Ctrl+L`**: edit lyric (`Enter` advances to next note)
- **`Delete` / `Backspace`**: delete selected event(s)
- **`Ctrl++` / `Ctrl+-` / `Ctrl+0` / `Ctrl+9`**: zoom in / out / reset (`125%`) / fit sheet to width (`Ctrl+9` works everywhere; when Source is focused, `Ctrl++`/`-`/`0` control Source font size)
- **`Ctrl+Z` / `Ctrl+Shift+Z`**: undo / redo (shared across visual edits, source edits, and Format) · **`Ctrl+S`**: save `.takt`

**Accidentals, ties, and slurs:**
- **None** removes a written accidental, so the note follows the key signature; clicking the active accidental again does the same
- A **tie** joins a note to the next note of the same pitch; they sound as one longer note, so its end is fixed
- A **slur** is a phrase mark over any notes. Select several notes and press `S` to slur from the first to the last, or use **Slur shorter** / **Slur longer** in the inspector to move its end

While playing, the sheet follows the playhead. Scroll away and it stays where you put it; it follows again once the playhead is back in view, or after Play or a seek.

**Source panel (Simple and Studio modes):**
- **Soft Wrap** (`Alt+Z`): wrap long lines to panel width
- **Format** (`Ctrl+Shift+F`): format source canonically
- **Status** (right side of toolbar): measure and staff count, or the first parse error (click to scroll to that line)
- **`?`**: syntax reference popover
- **Font size** (8 to 32 px): View menu, `Ctrl+Plus` / `Ctrl+Minus`, or `Ctrl+Scroll` over the panel (`Ctrl+0` resets)

### CLI Compiler (`takt_cli`)

```sh
./build/release/takt_cli examples/nocturne.takt -o nocturne.pdf
./build/release/takt_cli examples/nocturne.takt -o nocturne.svg
./build/release/takt_cli examples/nocturne.takt -o nocturne.png --dpi 240
./build/release/takt_cli examples/nocturne.takt -o nocturne.jpg --quality 95
./build/release/takt_cli examples/jingle_bells.takt -o jingle_bells.mp3 --bitrate 192
./build/release/takt_cli examples/ode_to_joy.takt --dark --transparent -o ode.png
```

Options:
- `-o, --output <path>`: output path (`.pdf`, `.svg`, `.png`, `.jpg`, `.mp3`, `.takt`); pass `-` as input to read stdin
- `--dpi <float>`: raster DPI for PNG/JPG (default: `200`)
- `--quality <1-100>`: JPG quality (default: `92`)
- `--bitrate <kbps>`: MP3 bitrate (default: `192`; `128`, `192`, `256`, `320`)
- `--sample-rate <hz>`: MP3 sample rate (default: `44100`; `32000`, `44100`, `48000`)
- `--paper <a4|letter>`: page size (default: `a4`)
- `--dark`: dark paper with light ink
- `--transparent`: transparent background (SVG/PNG)
- `--page <n>`: export only 1-based page `<n>` (SVG/PNG/JPG)
- `--stitch`: combine multi-page SVG/PNG/JPG into one tall file (default exports `-1`, `-2`, ... per page)
- `--sample <ode|nocturne|entchen|jingle>`: render a built-in sample score

### Formatting

`takt_cli --format`, `takt_lsp`, and the in-app **Format** button apply the same canonical layout:

- Header lines align values within each header block (`key: value`)
- Single spaces between music tokens; no inner padding in chords, tuplets, or slurs (`[C4 E4]/2`, `3{C4/8 D4/8 E4/8}`)
- Music lines over 100 columns wrap after a barline; manual line breaks and comments are preserved
- One blank line separates the header from music and precedes each `staff:` block

Formatting verifies that the output parses to the same score and skips files with parse errors. Visual edits patch only the modified spans in the source so comments, blank lines, and line grouping stay intact.

```sh
./build/release/takt_cli --format song.takt            # print to stdout
./build/release/takt_cli --format -i examples/*.takt   # rewrite in place
./build/release/takt_cli --format --check *.takt       # exit 1 if unformatted
./build/release/takt_cli --format --width 80 - < song.takt
```

### Helix / External Editors

On Linux, run `./editors/install_helix.sh` (`--uninstall` to remove) from either a release archive or a source checkout. For Windows steps, LSP details, `.scm` queries, and live preview setup, see [editors/README.md](editors/README.md).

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
| --- | --- |
| Notes & Accidentals | `C4/4`, `F#4/8`, `Bb3/2.`, `F=4/4`, `C##5`, `Dbb4` (octave and duration carry forward) |
| Durations & Dots | `/1`, `/2`, `/4`, `/8`, `/16`, `/32`, dotted `.`, double-dotted `..` |
| Chords | `[C4 E4 G4]/2`, `[D4 F#4 A4]/4.` |
| Lyrics | `C4/4 "Al-" D4/4 "le"`, `[G4 B4]/4! "Jin-"` (trailing `-` centers a hyphen; UTF-8) |
| Rests | `r/4`, `r/8.`, `R` (whole-measure rest) |
| Tuplets | `3{C4/8 D4/8 E4/8}`, `5:4{C4/16 D4/16 E4/16 F4/16 G4/16}` |
| Ties & Slurs | `C4/2~ C4/4` (tie), `(C4/4 D4/4 E4/4)` (slur) |
| Articulations | `!` staccato, `^` accent, `_` tenuto, `@` fermata |
| Dynamics | `\pp`, `\p`, `\mp`, `\mf`, `\f`, `\ff` |
| Barlines | `\|`, `\|\|`, `\|]`, `\|:`, `:\|`, `:\|:` |
| Inline Changes | `@time(6/8)`, `@key(Eb)`, `@clef(bass)`, `@tempo(108)` |

Supported clefs: `treble`, `bass`, `alto`, `tenor`. All 15 major and minor key signatures and arbitrary fractional time signatures are supported.

---

## Build from Source

Requires a C++20 compiler, `git`, `cmake`, and `curl` (plus `unzip` and `tar` on Linux). Dependencies (SDL3, Dear ImGui docking, stb, shine, Bravura, DejaVu) are fetched and pinned via `nobcpp.lock`.

### Linux

Install X11/Wayland/audio headers required to build SDL3 (SDL3 loads them dynamically at runtime):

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
./nobcpp run tests                         # run core tests
```

Build flags:
- `./nobcpp --no-gui run tests`: build core, CLI, LSP, and tests without SDL3/ImGui
- `./nobcpp --no-grammar`: skip compiling the Tree-sitter shared library
- `./nobcpp release --static-runtime`: statically link `libstdc++` and `libgcc`

### Windows (`clang-cl` / MSVC)

From a Visual Studio Developer PowerShell or Command Prompt with `git`, `cmake`, and `ninja`:

```powershell
clang-cl /nologo /std:c++20 /EHsc /O2 nobcpp.cpp /Fe:nobcpp.exe
.\nobcpp.exe release
.\build\release\takt.exe
.\build\release\tests.exe
```

Standard `cl /nologo /std:c++20 /EHsc /O2 nobcpp.cpp /Fe:nobcpp.exe` also works.

### Tests

Test suites, GUI tests, sanitizers, and fuzzing are documented in [tests/README.md](tests/README.md).

---

## License

Takt is released under the [MIT License](LICENSE), Copyright (c) 2026 Felix Kimmerle.

### Third-Party Libraries & Embedded Fonts

- **[Bravura](https://github.com/steinbergmedia/bravura)** (Steinberg): SIL Open Font License 1.1
- **[DejaVu Fonts](https://github.com/dejavu-fonts/dejavu-fonts)**: Bitstream Vera / DejaVu License
- **[SDL3](https://github.com/libsdl-org/SDL)**: zlib License
- **[Dear ImGui](https://github.com/ocornut/imgui)**: MIT License
- **[Dear ImGui Test Engine](https://github.com/ocornut/imgui_test_engine)** (optional `gui_tests` build only, not shipped): Dear ImGui Test Engine License, free for open-source projects
- **[stb](https://github.com/nothings/stb)**: Public Domain / MIT
- **[shine](https://github.com/toots/shine)**: LGPL-2.0-or-later; source commit is pinned in [nobcpp.lock](nobcpp.lock) and Takt can be rebuilt/relinked against a modified `shine` via `nobcpp`
