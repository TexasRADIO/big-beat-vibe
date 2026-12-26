#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The public source of The Big Beat for VIBE FM: everything vibe/big-beat compiles from, and nothing else of this
# repository (no board code, no vendor firmware, no reference documents). Usage: sh vibe/export.sh <empty folder>
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"; TO="$1"
mkdir -p "$TO/core" "$TO/voice" "$TO/ui" "$TO/vendor" "$TO/vibe" "$TO/LICENSES" "$TO/data/fm1-factory"
cp "$HERE"/core/*.c "$HERE"/core/*.h "$HERE"/core/*.inc "$TO/core/"
cp -R "$HERE"/voice/. "$TO/voice/"
rm -f "$TO"/voice/bb_scene.c "$TO"/voice/bb_scene.h    # BB1's scenes: another product's, not compiled here
cp "$HERE"/ui/bb_name.inc "$HERE"/ui/bb_bpm.inc "$HERE"/ui/bb_words.inc "$HERE"/ui/bb_type.inc "$TO/ui/"
cp -R "$HERE"/vendor/x0x "$TO/vendor/"
cp "$HERE"/assets/fonts/NunitoSans-OFL.txt "$TO/LICENSES/"
cp "$HERE"/LICENSES/* "$TO/LICENSES/"
cp "$HERE"/data/fm1-factory/README.md "$TO/data/fm1-factory/"
cp -R "$HERE"/vibe/big-beat "$TO/vibe/"; cp "$HERE"/vibe/make_icon.py "$HERE"/vibe/tour.json "$HERE"/vibe/export.sh "$TO/vibe/"
cp "$HERE"/vibe/hub/README.md "$HERE"/vibe/hub/fmhub.json "$HERE"/vibe/hub/card.png "$HERE"/vibe/hub/NOTICE.md "$TO/"
cp "$HERE"/vendor/x0x/UPSTREAM_LICENSE "$TO/LICENSE"
python3 "$HERE"/vibe/public_factory.py "$TO/core"
cp "$HERE"/vibe/public_factory.py "$TO/vibe/"
python3 "$HERE"/vibe/guide_pack.py "$TO/The-Big-Beat-Guide.html"
echo "exported to $TO"
