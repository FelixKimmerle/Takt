#!/usr/bin/env bash
# Sets up Helix for .takt files: the Tree-sitter grammar, its queries and the takt_lsp language server.
#
#   ./editors/install_helix.sh              install (or update)
#   ./editors/install_helix.sh --uninstall  remove everything it installed
#
# Works from a release archive (uses the prebuilt takt_lsp and grammar next to it) and from a source
# checkout (builds them first with ./nobcpp release). Everything goes into your Helix config folder
# ($XDG_CONFIG_HOME/helix, usually ~/.config/helix); no root needed.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
HX_CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/helix"
HX_RUNTIME_DIR="$HX_CONFIG_DIR/runtime"
LANG_TOML="$HX_CONFIG_DIR/languages.toml"
BEGIN_MARK="# >>> takt >>> (managed by install_helix.sh; --uninstall removes this block)"
END_MARK="# <<< takt <<<"

EXT="so"
if [ "$(uname -s)" = "Darwin" ]; then
    EXT="dylib"
fi

# Removes the marked block from languages.toml (other settings stay as they are).
remove_lang_block() {
    if [ -f "$LANG_TOML" ] && grep -qF "$BEGIN_MARK" "$LANG_TOML"; then
        local tmp
        tmp="$(mktemp "$LANG_TOML.XXXXXX")"
        awk -v b="$BEGIN_MARK" -v e="$END_MARK" '
            $0 == b { skip = 1; next }
            skip && $0 == e { skip = 0; next }
            !skip { print }' "$LANG_TOML" >"$tmp"
        mv "$tmp" "$LANG_TOML"
        return 0
    fi
    return 1
}

if [ "${1:-}" = "--uninstall" ]; then
    rm -f "$HX_RUNTIME_DIR/grammars/takt.$EXT"
    rm -rf "$HX_RUNTIME_DIR/queries/takt"
    if remove_lang_block; then
        echo "==> Removed the Takt block from $LANG_TOML."
    elif [ -f "$LANG_TOML" ] && grep -q 'name = "takt"' "$LANG_TOML"; then
        echo "==> $LANG_TOML has a 'takt' entry this script did not write; remove it by hand."
    fi
    echo "==> Removed the Takt grammar and queries from $HX_RUNTIME_DIR."
    exit 0
elif [ $# -gt 0 ]; then
    echo "usage: $0 [--uninstall]" >&2
    exit 2
fi

if [ -x "$ROOT_DIR/takt_lsp" ] && [ -f "$ROOT_DIR/takt.$EXT" ]; then
    BIN_DIR="$ROOT_DIR" # release archive: prebuilt files at the top
else
    echo "==> Building takt_lsp and the Tree-sitter grammar (./nobcpp release)..."
    (cd "$ROOT_DIR" && ./nobcpp release)
    BIN_DIR="$ROOT_DIR/build/release"
fi

echo "==> Installing the grammar takt.$EXT and queries into $HX_RUNTIME_DIR..."
mkdir -p "$HX_RUNTIME_DIR/grammars" "$HX_RUNTIME_DIR/queries/takt"
cp "$BIN_DIR/takt.$EXT" "$HX_RUNTIME_DIR/grammars/takt.$EXT"
cp "$ROOT_DIR/editors/tree-sitter-takt/queries/"*.scm "$HX_RUNTIME_DIR/queries/takt/"

# The block is rewritten on every run, so moving the folder and running the script again updates
# the takt_lsp path.
mkdir -p "$HX_CONFIG_DIR"
remove_lang_block || true
if [ -f "$LANG_TOML" ] && grep -q 'name = "takt"' "$LANG_TOML"; then
    echo "==> $LANG_TOML already has its own 'takt' entry; leaving it untouched."
else
    echo "==> Adding the Takt language and takt_lsp to $LANG_TOML..."
    if [ -s "$LANG_TOML" ] && [ -n "$(tail -c 1 "$LANG_TOML")" ]; then
        echo >>"$LANG_TOML" # the file does not end with a newline
    fi
    lsp_path="${BIN_DIR}/takt_lsp"
    lsp_path="${lsp_path//\\/\\\\}"
    lsp_path="${lsp_path//\"/\\\"}"
    cat >>"$LANG_TOML" <<EOF
$BEGIN_MARK
[language-server.takt-lsp]
command = "$lsp_path"

[[language]]
name = "takt"
scope = "source.takt"
file-types = ["takt"]
comment-token = "//"
auto-format = true
language-servers = ["takt-lsp"]
indent = { tab-width = 2, unit = "  " }
$END_MARK
EOF
fi

for hx in helix hx; do
    if command -v "$hx" >/dev/null 2>&1; then
        echo "==> $hx --health takt:"
        "$hx" --health takt || true
        break
    fi
done
