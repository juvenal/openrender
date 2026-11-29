#!/usr/bin/env bash
# Spec 059 old-.slo check (FR-009, SC-009). A committed fixture is not possible (bitcode is tied to the LLVM that wrote it), so
# the starting tree's compiler made the old bitcode once (build/start-tree/inventory, T009) and this script uses it:
#
#   old_slo_check.sh [--build <dir>] [--start-tree <dir>] [--mutation-check]
#
# Scenes: the lightsource-two-slo-* scenes of tests/visual/lightsource-scenes.cmake and the *_slo.rib scenes of the Shadow236_* tests
# (written into <build>/tests/visual/shadow236 at configure). For each scene it
#   1. collects the shader names the scene binds (LightSource, Surface, Displacement, Atmosphere, Interior, Exterior, Imager),
#   2. copies the starting tree's .slo of each, by basename, into <start-tree>/slo-flat (a basename that two inventory paths make is
#      refused: exit 2),
#   3. renders the scene twice with orender, once with the rebuilt shaders and once with slo-flat first on SHADERS, and
#   4. compares the two float TIFFs byte for byte (cmp).
# Prints "SAME <scene>" or "DIFFERENT <scene>" and exits 1 on any difference, 2 on an unreadable input (no scene, a missing .slo, a
# render that wrote nothing: gotcha 43), 0 when every pair is identical.
#
# --mutation-check: the same comparison for lightsource-two-slo-reyes with slo-flat's lightsource_surface.slo replaced by one
# compiled from a deliberately different source (sum += 2 * kk); exits 0 only when the mismatch is reported (exit 3 otherwise).
set -u

BUILD=build
START=""
MUT=0
while [ $# -gt 0 ]; do
    case "$1" in
        --build) BUILD="$2"; shift 2 ;;
        --start-tree) START="$2"; shift 2 ;;
        --mutation-check) MUT=1; shift ;;
        *) echo "old_slo_check.sh: bad argument $1" >&2; exit 2 ;;
    esac
done
die() { echo "old_slo_check.sh: $*" >&2; exit 2; }

BUILD=$(cd "$BUILD" 2>/dev/null && pwd) || die "no build directory"
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
[ -n "$START" ] || START="$BUILD/start-tree"
INV="$START/inventory"
FLAT="$START/slo-flat"
[ -d "$INV" ] || die "no $INV"
ORENDER="$BUILD/src/orender/orender"
[ -x "$ORENDER" ] || die "no $ORENDER"
SCRATCH="$BUILD/old-slo-check"
mkdir -p "$SCRATCH" "$FLAT" || die "cannot create directories"

REBUILT="$BUILD/tests/visual/shadow236:$BUILD/tests/visual/shaders:$BUILD/shaders"
export ORENDERHOME="$BUILD/tests/visual/_home"
export DISPLAYS="$BUILD/src/display/file"
export GEOMETRIES="$ROOT/geometry"

scenes=("$ROOT"/examples/rib/tests/lightsource-two-slo-*.rib "$BUILD"/tests/visual/shadow236/*_slo.rib)
[ ${#scenes[@]} -ge 2 ] || die "no scene"

names_of() { # shader names bound by a rib
    sed -n -E 's/^[[:space:]]*(LightSource|Surface|Displacement|Atmosphere|Interior|Exterior|Imager)[[:space:]]+"([^"]+)".*/\2/p' "$1" | sort -u
}

old_slo_of() { # the starting tree's .slo of a basename; refuses a collision
    local found
    found=$(find "$INV" -name "$1.slo" -type f | sort)
    [ -n "$found" ] || return 1
    [ "$(echo "$found" | wc -l)" -eq 1 ] || { echo "old_slo_check.sh: basename collision for $1:" >&2; echo "$found" >&2; exit 2; }
    echo "$found"
}

render() { # render <rib> <shaders> <outdir> -> <outdir>/<display>.tif
    local rib="$1" shaders="$2" out="$3" tif
    mkdir -p "$out"
    tif=$(sed -n -E 's/^Display[[:space:]]+"([^"]+)".*/\1/p' "$rib" | head -1)
    [ -n "$tif" ] || die "$rib has no Display"
    ( cd "$out" && rm -f "$tif" && SHADERS="$shaders" "$ORENDER" "$rib" >render.log 2>&1 )
    [ -s "$out/$tif" ] || die "no image from $rib (see $out/render.log)"
    echo "$out/$tif"
}

compare_scene() { # compare_scene <rib> <flatdir>
    local rib="$1" flat="$2" scene a b
    scene=$(basename "$rib" .rib)
    a=$(render "$rib" "$REBUILT" "$SCRATCH/$scene/new") || exit 2
    b=$(render "$rib" "$flat:$REBUILT" "$SCRATCH/$scene/old") || exit 2
    if cmp -s "$a" "$b"; then echo "SAME      $scene"; return 0; fi
    echo "DIFFERENT $scene"
    return 1
}

# the starting tree's .slo of every shader of every scene, into one flat directory
if [ "$MUT" -eq 0 ]; then
    for rib in "${scenes[@]}"; do
        for n in $(names_of "$rib"); do
            [ "$n" = null ] && continue
            src=$(old_slo_of "$n") || die "no starting-tree .slo for $n (scene $(basename "$rib"))"
            cp -p "$src" "$FLAT/$n.slo" || die "cannot copy $src"
        done
    done
    bad=0; n=0
    for rib in "${scenes[@]}"; do
        n=$((n + 1))
        compare_scene "$rib" "$FLAT" || bad=$((bad + 1))
    done
    echo "$n scene(s), $bad different"
    [ "$bad" -eq 0 ] || exit 1
    exit 0
fi

# mutation check
MUTDIR="$START/slo-flat-mut"
mkdir -p "$MUTDIR" || die "cannot create $MUTDIR"
rib="$ROOT/examples/rib/tests/lightsource-two-slo-reyes.rib"
for n in $(names_of "$rib"); do
    src=$(old_slo_of "$n") || die "no starting-tree .slo for $n"
    cp -p "$src" "$MUTDIR/$n.slo" || die "cannot copy $src"
done
sed 's/sum += kk;/sum += 2 * kk;/' "$ROOT/tests/visual/shaders/lightsource_surface.sl" >"$SCRATCH/lightsource_surface.sl"
cmp -s "$SCRATCH/lightsource_surface.sl" "$ROOT/tests/visual/shaders/lightsource_surface.sl" && die "the mutation changed nothing"
"$START/oshader" -q --jit -I "$ROOT/shaders/includes" -o "$MUTDIR/lightsource_surface.slo" "$SCRATCH/lightsource_surface.sl" >"$SCRATCH/mutate.log" 2>&1 \
    || die "cannot compile the mutated shader (see $SCRATCH/mutate.log)"
if compare_scene "$rib" "$MUTDIR"; then
    echo "mutation NOT detected" >&2
    exit 3
fi
echo "mutation detected"
exit 0
