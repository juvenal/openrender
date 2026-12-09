#!/bin/bash
# Render the two scenes of the four site page images and write the SHA-256 of each output tif (spec 060, T015 and T146).
#   specs/060-shadow-consistency/tools/page_images.sh <label>     (run from the worktree root; label "before" or "after")
# The scenes are copies of docs/site/static/images/scenes/{raytraced-shadows,soft-raytraced-shadows}.rib and softdistant.sl
# (tools/page-scenes/, read from the unmerged branch docs/hugo-viewport: this tree has no site images). The page images are the
# PNG conversions of the four tifs; the hash is of the tif the renderer writes.
# The renders run through cpujob (call this script as `cpujob <label> sh <this script> <label>`); the oshader compile of softdistant.sl is
# one light compile. Output: specs/060-shadow-consistency/tools/page-images-<label>.sha256
set -e
LABEL=$1
ROOT=$(pwd)
B=$ROOT/build
W=$B/page-images-$LABEL
rm -rf "$W"; mkdir -p "$W"
cp specs/060-shadow-consistency/tools/page-scenes/* "$W/"
cd "$W"
"$B/src/oshader/oshader" -o softdistant.rslo softdistant.sl > /dev/null
for r in raytraced-shadows soft-raytraced-shadows; do
  DISPLAYS=$B/src/display/file SHADERS=".:$B/shaders" TEXTURES="." GEOMETRIES="$ROOT/geometry" \
    "$B/src/orender/orender" "$r.rib" > "$r.log" 2>&1
done
( for f in raytraced-shadow-opaque raytraced-shadow-opacity soft-shadow-1-sample soft-shadow-64-samples; do shasum -a 256 "$f.tif"; done ) \
  > "$ROOT/specs/060-shadow-consistency/tools/page-images-$LABEL.sha256"
cat "$ROOT/specs/060-shadow-consistency/tools/page-images-$LABEL.sha256"
