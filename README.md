# Takt

A fast, minimal C++20 sheet music editor, engraver, synthesizer, and LaTeX-like music compiler built with **SDL3**, **Dear ImGui (docking)**, and [nobcpp](https://github.com/FelixKimmerle/nobcpp).

## Features

- **Visual & Source ("Simple") Modes:**
  - **Visual Mode:** Large high-DPI sheet viewport with mouse clicking, vertical pitch dragging, hover ghost-note preview, right-click context menus, full keyboard editing, undo/redo, and dockable Palette & Inspector panels.
  - **Simple (`.takt`) Mode:** Analogous to LaTeX / [FeX](https://github.com/FelixKimmerle/FeX) — edit human-readable `.takt` music notation side-by-side with instant live sheet engraving and line:column error diagnostics.
  - **Studio Mode:** All panels (Sheet, Palette, Inspector, `.takt` Source) dockable freely.
- **Minimal, Modern UI:** Libadwaita / Apple-inspired theme with **Light** and **Dark** modes (plus optional dark-paper rendering).
- **Publication-Grade Engraving:** Embedded **Bravura** (SMuFL) music font + **DejaVu** typography, supporting treble/bass/alto/tenor clefs, arbitrary time signatures (`4/4`, `3/4`, `6/8`, `5/4`, `7/8`, `12/8`, ...), all 15 major & minor key signatures, sharps/flats/naturals/double accidentals, automatic beaming, chords (accords), triplets & arbitrary `p:q` tuplets, ties, slurs, rests, dynamics (`pp`–`ff`), articulations (staccato, accent, tenuto, fermata), and multi-staff / grand-staff scores.
- **Exports:**
  - **PDF** (pure C++ multi-page vector PDF 1.4 with glyph outlines)
  - **SVG** (self-contained vector SVG with glyph outlines)
  - **PNG & JPG** (antialiased CPU rasterizer with configurable DPI, quality, and transparency)
  - **`.takt`** (lossless, human-readable text format)
- **Built-in Polyphonic Synthesizer:** SDL3 audio playback with smooth playhead tracking, instant pitch preview while editing, and an extensible `InstrumentProfile` architecture (`Piano`, `Electric Piano`, `Organ`, `Plucked`, `Harpsichord`, `Soft Sine`).

## Build & Run

Requires a C++20 compiler, `git`, `cmake`, and `curl`/`tar`/`unzip`. All dependencies (`SDL3`, `Dear ImGui docking`, `stb`, `Bravura`, `DejaVu`) are fetched and pinned automatically by `nobcpp`.

```sh
c++ -std=c++20 -o nobcpp nobcpp.cpp       # bootstrap once; self-rebuilds afterwards
./nobcpp run takt                         # launch desktop editor
./nobcpp run takt -- examples/nocturne.takt
./nobcpp release                          # optimized build in build/release/
./nobcpp run tests                        # run unit & export tests
./nobcpp --no-gui run tests               # fast core-only build & tests (no SDL3)
```

## CLI Usage (LaTeX-like Compiler)

```sh
./build/debug/takt_cli examples/nocturne.takt -o nocturne.pdf
./build/debug/takt_cli examples/nocturne.takt -o nocturne.svg
./build/debug/takt_cli examples/nocturne.takt -o nocturne.png --dpi 240
./build/debug/takt_cli examples/nocturne.takt -o nocturne.jpg --quality 95
./build/debug/takt_cli examples/ode_to_joy.takt --dark -o ode_dark.png
```

## Helix Editor Setup (Tree-sitter + LSP + Live Preview)

Takt ships with a Tree-sitter grammar (`editors/tree-sitter-takt/`) and a native C++ LSP server (`takt_lsp`, sharing the same `takt_core` analyzer as the in-app syntax-highlighted editor):

```sh
./editors/install_helix.sh
```

This builds `takt_lsp`, compiles `takt.so` into `~/.config/helix/runtime/grammars/`, installs `highlights.scm`/`indents.scm`/`textobjects.scm`, and registers `takt` in `~/.config/helix/languages.toml`.

For a LaTeX-style live preview workflow, open a file in both Helix and Takt simultaneously — Takt watches the file on disk and automatically re-engraves every time you `:w` in Helix:

```sh
./build/release/takt examples/nocturne.takt &
helix examples/nocturne.takt
```

## `.takt` Format Overview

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
| \mp (B4/4 D5/4 G5/4) | 3{F#5/8 E5/8 D5/8} B4/4 A4/4 | [G4 B4 D5]/2 C5/4 | B4/2~ B4/4 |]

staff: Left Hand (clef: bass, instrument: piano)
| G2/4 [D3 G3 B3]/2 | D2/4 [A2 D3 F#3]/2 | E2/4 [B2 E3 G3]/2 | [G2 D3 G3]/2. |]
```

| Feature | Syntax |
|---|---|
| Notes & Accidentals | `C4/4`, `F#4/8`, `Bb3/2.`, `F=4/4`, `C##5`, `Dbb4` (octave & duration are sticky) |
| Durations & Dots | `/1`, `/2`, `/4`, `/8`, `/16`, `/32`, dotted `.`, double-dotted `..` |
| Chords (Accords) | `[C4 E4 G4]/2`, `[D4 F#4 A4]/4.` |
| Rests | `r/4`, `r/8.`, `R` (whole-measure rest) |
| Tuplets | `3{C4/8 D4/8 E4/8}`, `5:4{C4/16 D4/16 E4/16 F4/16 G4/16}` |
| Ties & Slurs | `C4/2~ C4/4` (tie), `(C4/4 D4/4 E4/4)` (slur) |
| Articulations | `!` staccato, `^` accent, `_` tenuto, `@` fermata |
| Dynamics | `\pp`, `\p`, `\mp`, `\mf`, `\f`, `\ff` |
| Barlines | `\|`, `\|\|`, `\|]`, `\|:`, `:\|`, `:\|:` |
| Inline Changes | `@time(6/8)`, `@key(Eb)`, `@clef(bass)`, `@tempo(108)` |

## Keyboard Shortcuts (Visual Mode)

- **`Space`** — Play / Pause
- **`Left` / `Right`** — Navigate notes & rests
- **`Up` / `Down`** — Shift pitch diatonically (**`Shift+Up/Down`**: chromatic semitone)
- **`A`–`G`** — Insert note (**`Shift` + `A`–`G`**: stack into chord)
- **`R`** — Insert rest
- **`1`–`6`** — Duration (`1/1`, `1/2`, `1/4`, `1/8`, `1/16`, `1/32`)
- **`.`** — Toggle dot · **`T`** — Toggle tie · **`Ctrl+3`** — Toggle triplet
- **`Delete` / `Backspace`** — Delete selected event
- **`Ctrl+Z` / `Ctrl+Shift+Z`** — Undo / Redo · **`Ctrl+S`** — Save `.takt`
- **Mouse:** Click to select, **drag vertically** to change pitch, **`Shift+Click`** to insert note, **`Ctrl+Scroll`** to zoom, **Middle-drag** to pan.
