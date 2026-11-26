#!/usr/bin/env bash
# Spec 059 byte comparison of rendered outputs (FR-018, SC-005).
#
#   compare_outputs.sh --make <manifest> <dir>... [--ext "tif exr ..."] [--all]
#   compare_outputs.sh <manifest> <dir>... [--ext "tif exr ..."] [--all]
#
# --make writes a sha256 manifest of every image and data file under the given directories:
# one line "<sha256>  <key>", sorted by key. The key is the path relative to the directory
# argument when there is one directory, and "<basename of the directory>/<relative path>" when
# there are several (two arguments with the same basename are refused). So copying each output
# directory D into one parent P (cp -R D P/) gives the same keys for "--make m P" as for
# "--make m D1 D2 ..." on the originals, and a manifest of the copies can be checked against the
# live directories, wherever they sit.
#
# Without --make the manifest is checked against the directories: prints
#   ADDED     <key>   a file now under the directories that the manifest does not list
#   MISSING   <key>   a manifest entry with no file
#   DIFFERENT <key>   the sha256 differs
# and exits 1 on any of them, 0 when all match, 2 on an unreadable input.
#
# Files taken: the default extension list below, or --ext "<space separated, no dot>" (replaces it;
# the default is the list of extensions of the starting tree's baseline run, recorded in validation.md at T011),
# or --all (every regular file). Fails (exit 2) on an empty manifest or when --make finds no file:
# an unreadable input must fail (gotcha 43).
set -u

DEFAULT_EXT="tif gpm icache cpm pix png ptc ppm hdr exr"

die() { echo "compare_outputs.sh: $*" >&2; exit 2; }

MAKE=0
EXTS=$DEFAULT_EXT
ALL=0
POS=()
while [ $# -gt 0 ]; do
  case "$1" in
    --make) MAKE=1; shift;;
    --ext)  [ $# -ge 2 ] || die "--ext expects a list"; EXTS="$2"; shift 2;;
    --all)  ALL=1; shift;;
    -h|--help) sed -n '2,/^set -u/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'; exit 0;;
    -*) die "unknown option: $1";;
    *)  POS+=("$1"); shift;;
  esac
done
[ "${#POS[@]}" -ge 2 ] || die "usage: compare_outputs.sh [--make] <manifest> <dir>... (see --help)"
MANIFEST=${POS[0]}
DIRS=("${POS[@]:1}")
for d in "${DIRS[@]}"; do [ -d "$d" ] || die "not a directory: $d"; done
if [ "${#DIRS[@]}" -gt 1 ]; then
  dup=$(for d in "${DIRS[@]}"; do basename "${d%/}"; done | LC_ALL=C sort | uniq -d | head -1)
  [ -z "$dup" ] || die "two directories are named '$dup': keys would collide"
fi

# listing: "<sha256>  <key>" for every selected file, sorted by key.
listing() {
  local d f e keep pre
  for d in "${DIRS[@]}"; do
    d=${d%/}
    pre=""
    [ "${#DIRS[@]}" -eq 1 ] || pre="$(basename "$d")/"
    (cd "$d" && find . -type f | LC_ALL=C sort) | while IFS= read -r f; do
      f=${f#./}
      keep=0
      if [ "$ALL" -eq 1 ]; then keep=1; else
        e=${f##*.}
        [ "$e" != "$f" ] || e=""
        for x in $EXTS; do [ "$e" = "$x" ] && { keep=1; break; }; done
      fi
      [ "$keep" -eq 1 ] || continue
      printf '%s  %s\n' "$(shasum -a 256 "$d/$f" | awk '{ print $1 }')" "$pre$f"
    done
  done | LC_ALL=C sort -t' ' -k3
}

if [ "$MAKE" -eq 1 ]; then
  tmp=$(mktemp "${TMPDIR:-/tmp}/compare_outputs.XXXXXX") || die "mktemp failed"
  listing > "$tmp"
  if [ ! -s "$tmp" ]; then rm -f "$tmp"; die "no file found under the directories: refusing to write an empty manifest"; fi
  mkdir -p "$(dirname "$MANIFEST")" && mv "$tmp" "$MANIFEST" || die "cannot write $MANIFEST"
  echo "compare_outputs: $(wc -l < "$MANIFEST" | tr -d ' ') files in $MANIFEST"
  exit 0
fi

[ -f "$MANIFEST" ] || die "manifest not found: $MANIFEST"
[ -s "$MANIFEST" ] || die "manifest is empty: $MANIFEST"
now=$(mktemp "${TMPDIR:-/tmp}/compare_outputs.XXXXXX") || die "mktemp failed"
trap 'rm -f "$now"' EXIT
listing > "$now"
awk '
  FNR == NR { want[substr($0, 67)] = $1; next }
  { have[substr($0, 67)] = $1 }
  END {
    bad = 0
    for (k in want) {
      if (!(k in have)) { print "MISSING   " k; bad++ }
      else if (want[k] != have[k]) { print "DIFFERENT " k; bad++ }
    }
    for (k in have) if (!(k in want)) { print "ADDED     " k; bad++ }
    printf "compared %d manifest entries, %d differences\n", length(want), bad > "/dev/stderr"
    exit bad ? 1 : 0
  }' "$MANIFEST" "$now" | LC_ALL=C sort
exit "${PIPESTATUS[0]}"
