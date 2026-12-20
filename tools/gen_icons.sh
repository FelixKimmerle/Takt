#!/bin/sh
# Regenerates the app icon files from assets/takt.svg. The results are committed, so building Takt
# needs neither tool; run this after changing the SVG.
#
#     sh tools/gen_icons.sh        # needs rsvg-convert (librsvg) and python3
#
# assets/icons/takt-<size>.png   window icon (embedded in takt, SDL picks the best size)
# assets/icons/takt.ico          Windows executable icon (Explorer, shortcuts, taskbar)
set -eu
cd "$(dirname "$0")/.."
mkdir -p assets/icons
sizes="16 24 32 48 64 128 256"
for size in $sizes; do
    rsvg-convert -w "$size" -h "$size" assets/takt.svg -o "assets/icons/takt-$size.png"
done

# An .ico is a small directory of images; PNG entries (Windows Vista and later) keep it small.
python3 - $sizes <<'EOF'
import struct, sys
sizes = [int(s) for s in sys.argv[1:]]
pngs = [open(f"assets/icons/takt-{s}.png", "rb").read() for s in sizes]
out = struct.pack("<HHH", 0, 1, len(pngs))
offset = 6 + 16 * len(pngs)
for size, png in zip(sizes, pngs):
    dim = 0 if size >= 256 else size  # 0 means 256
    out += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(png), offset)
    offset += len(png)
open("assets/icons/takt.ico", "wb").write(out + b"".join(pngs))
EOF
echo "wrote assets/icons/"
