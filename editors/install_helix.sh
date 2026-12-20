#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
HX_CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/helix"
HX_RUNTIME_DIR="$HX_CONFIG_DIR/runtime"

echo "==> Building takt_lsp and Tree-sitter grammar via nobcpp (release)..."
(cd "$ROOT_DIR" && ./nobcpp release)

EXT="so"
if [ "$(uname -s)" = "Darwin" ]; then
    EXT="dylib"
fi

echo "==> Installing Tree-sitter grammar takt.$EXT and Helix queries..."
mkdir -p "$HX_RUNTIME_DIR/grammars" "$HX_RUNTIME_DIR/queries/takt"
cp "$ROOT_DIR/build/release/takt.$EXT" "$HX_RUNTIME_DIR/grammars/takt.$EXT"
cp "$ROOT_DIR/editors/tree-sitter-takt/queries/"*.scm "$HX_RUNTIME_DIR/queries/takt/"

LANG_TOML="$HX_CONFIG_DIR/languages.toml"
mkdir -p "$HX_CONFIG_DIR"
if [ ! -f "$LANG_TOML" ] || ! grep -q 'name = "takt"' "$LANG_TOML"; then
    echo "==> Appending Takt configuration to $LANG_TOML..."
    cat >> "$LANG_TOML" <<EOF

[language-server.takt-lsp]
command = "$ROOT_DIR/build/release/takt_lsp"

[[language]]
name = "takt"
scope = "source.takt"
file-types = ["takt"]
comment-token = "//"
auto-format = true
language-servers = ["takt-lsp"]
indent = { tab-width = 2, unit = "  " }
EOF
else
    echo "==> $LANG_TOML already contains a 'takt' entry; leaving untouched."
fi

echo "==> Checking Helix health for takt:"
helix --health takt || true
