# Testing

All test suites, fixtures, and fuzzing inputs live in `tests/`.

| Folder | Target | Scope |
| --- | --- | --- |
| `tests/core/` | `tests` | Parser, formatter, serializer, layout, and export: golden files, exhaustive pitch/clef/key checks, and randomized round-trip scores |
| `tests/app/` | `app_tests` | Editor document model: randomized edit sequences (valid source and preserved comments after every step; exact undo/redo), file dialog paths, `settings.ini` |
| `tests/gui/` | `gui_tests` | Full editor driven by [Dear ImGui Test Engine](https://github.com/ocornut/imgui_test_engine): themes, modes, selection, transpose/undo, transport, source panel, View menu, minimum window layout, settings persistence, syntax contrast; runs at UI scale 1 and 2 (optional build) |
| `tests/lsp/` | `lsp_e2e.py` | End-to-end stdio protocol checks against `takt_lsp` |
| `tests/fuzz/` | `fuzz_takt` | libFuzzer target covering `.takt` parsing, formatting, and language analysis, with seed corpus and dictionary |
| `tests/data/` | | File-based cases: formatter input/output pairs, expected parse errors, round-trip regressions, layout goldens |
| `tests/common/` | | Shared test harness and text invariants used by core tests and the fuzzer |

## Build and Run

```sh
./nobcpp run tests                          # core tests
./nobcpp run app_tests                      # editor model tests
./nobcpp --gui-tests run gui_tests          # GUI tests (fetches Dear ImGui Test Engine on first use)
python3 tests/lsp/lsp_e2e.py build/debug/takt_lsp
```

`./nobcpp release` builds the compiled suites into `build/release/` (used by CI). Test binaries locate `tests/data/` automatically regardless of working directory.

## Common Options

- **Filter by test name:** `./build/debug/tests golden`, `./build/debug/gui_tests theme`
- **Watch GUI tests on screen:** `./build/debug/gui_tests --visible --slow` (requires a display; by default they run offscreen with the dummy audio driver and render only inspected frames)
- **Single UI scale:** `./build/debug/gui_tests --ui-scale 1.5` (default runs both 1 and 2)
- **Increase randomized test count:** `TAKT_TEST_SCALE=10 ./build/release/tests` (debug builds run 1/5 of the release count)
- **Update golden files:** `TAKT_UPDATE_GOLDEN=1 ./build/debug/tests` (review the diff before committing)
- **Add a regression case without writing code:** drop a `.takt` file into `tests/data/roundtrip/` (must round-trip) or `tests/data/parse_errors/` (with a `// expect-error: line:col message` comment)

## Sanitizers and Fuzzing

```sh
./nobcpp asan --gui-tests                   # AddressSanitizer + UBSan build in build/asan/
UBSAN_OPTIONS=halt_on_error=1 ./build/asan/tests && ./build/asan/app_tests && ./build/asan/gui_tests

CXX=clang++ ./nobcpp --fuzz --no-gui         # requires clang; builds build/debug-fuzz/fuzz_takt
mkdir -p /tmp/takt-corpus
UBSAN_OPTIONS=halt_on_error=1 ./build/debug-fuzz/fuzz_takt -dict=tests/fuzz/takt.dict \
    -max_len=4096 -max_total_time=600 /tmp/takt-corpus tests/fuzz/corpus
```

Fuzzer crashes are written to `crash-<hash>` in the current directory. Replay with `./build/debug-fuzz/fuzz_takt crash-<hash>` and add a minimal reproducer under `tests/data/`.
