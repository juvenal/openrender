#!/usr/bin/env bash
# Spec 059 inventory (FR-006, FR-023): compile every .sl of the tree with one oshader and
# compare two such runs by name.
#
#   inventory.sh [--oshader <path>] --out <dir> [--root <repo>] [--dso-dir <dir>]
#                [--no-jit] [--min N]
#   inventory.sh --compare <dirA> <dirB> [--min N]
#
# Run (not compare) compiles every .sl under shaders/, tests/, src/ and examples/ of the repo
# root to <dir>/<relpath>/<name>.rslo and, unless --no-jit, with --jit to <dir>/<relpath>/<name>.slo
# (-I <root>/shaders/includes; the tests/plugins/shadeop/probe*.sl also get their DSO directories
# from <dso-dir>, default <root>/build/tests/plugins/shadeop, as tests/plugins/shadeop/CMakeLists.txt
# gives them). It skips src/libshader/tests/fixtures/light_globals/ (refusal fixtures owned by
# LibShader_LightGlobalsScope). It writes <dir>/index.tsv, one row per source, tab separated:
#   path  rslo_exit  slo_exit  first_message  rslo_sha256  slo_sha256
# (slo_exit and slo_sha256 are "-" with --no-jit; a sha256 is "-" when the output was not made).
# first_message is the first line of oshader's output that says Error, else the first line that is
# neither "Compiling ..." nor "... compiled ...", taken from the rslo run, or the slo run if only
# that failed.
#
# Compare mode, A against B by path. Prints
#   CHANGED   <path> <rslo|slo>   A and B both made the output and the sha256 differ
#   REFUSED   <path> <rslo|slo>   A made the output and B did not
#   NEWFAIL   <path>              a path only in B that does not compile (a "new" path must compile)
#   new       <path>              a path only in B that compiles (informational, not a difference)
#   gone      <path>              a path only in A (informational: a removed source; a difference only
#                                 if it had compiled, then it prints REFUSED too)
#   fixed     <path> <rslo|slo>   A failed and B made the output (informational)
# and exits 1 on any CHANGED, REFUSED or NEWFAIL.
#
# Gotcha 43: an unreadable input must fail. Exit 2 when an index is missing or empty, or when fewer
# than --min (default 300) shaders compiled to .rslo in the run or in either index of a compare.
# Exit 2 as well for a bad command line. --min exists so the checks can be exercised on tiny inputs.
set -u

MIN=300
MODE=run
OSHADER=""
OUT=""
ROOT=""
DSO_DIR=""
JIT=1
CMP_A=""
CMP_B=""

usage() { sed -n '2,/^set -u/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'; }
die() { echo "inventory.sh: $*" >&2; exit 2; }

while [ $# -gt 0 ]; do
  case "$1" in
    --oshader) [ $# -ge 2 ] || die "--oshader expects a path"; OSHADER="$2"; shift 2;;
    --out)     [ $# -ge 2 ] || die "--out expects a directory"; OUT="$2"; shift 2;;
    --root)    [ $# -ge 2 ] || die "--root expects a directory"; ROOT="$2"; shift 2;;
    --dso-dir) [ $# -ge 2 ] || die "--dso-dir expects a directory"; DSO_DIR="$2"; shift 2;;
    --min)     [ $# -ge 2 ] || die "--min expects a number"; MIN="$2"; shift 2;;
    --no-jit)  JIT=0; shift;;
    --compare) [ $# -ge 3 ] || die "--compare expects two directories"; MODE=compare; CMP_A="$2"; CMP_B="$3"; shift 3;;
    -h|--help) usage; exit 0;;
    *) die "unknown argument: $1";;
  esac
done
case "$MIN" in ''|*[!0-9]*) die "--min expects a non-negative integer";; esac

# compiled <index>: the number of rows whose rslo_exit is 0 (the file is read, so a missing one is 0).
compiled() { awk -F'\t' '$2 == "0" { n++ } END { print n + 0 }' "$1"; }

# ------------------------------------------------------------------ compare
if [ "$MODE" = compare ]; then
  [ -n "$CMP_A" ] && [ -n "$CMP_B" ] || die "--compare expects two directories"
  for d in "$CMP_A" "$CMP_B"; do
    [ -s "$d/index.tsv" ] || { echo "inventory.sh: $d/index.tsv is missing or empty" >&2; exit 2; }
  done
  for d in "$CMP_A" "$CMP_B"; do
    n=$(compiled "$d/index.tsv")
    [ "$n" -ge "$MIN" ] || { echo "inventory.sh: only $n shaders compiled in $d (need $MIN)" >&2; exit 2; }
  done
  # Two passes in one awk: file A fills the table, file B is read against it.
  awk -F'\t' -v OFS=' ' '
    function made(sha) { return sha != "" && sha != "-" }
    FNR == NR { ea[$1] = $2; sa[$1] = $3; ra[$1] = $5; la[$1] = $6; inA[$1] = 1; order[++na] = $1; next }
    { inB[$1] = 1; eb[$1] = $2; sb[$1] = $3; rb[$1] = $5; lb[$1] = $6 }
    END {
      bad = 0
      for (i = 1; i <= na; i++) {
        p = order[i]
        if (!(p in inB)) { print "gone", p; if (made(ra[p]) || made(la[p])) { print "REFUSED", p, "(removed)"; bad++ } continue }
        if (made(ra[p]) && !made(rb[p])) { print "REFUSED", p, "rslo"; bad++ }
        else if (made(ra[p]) && ra[p] != rb[p]) { print "CHANGED", p, "rslo"; bad++ }
        else if (!made(ra[p]) && made(rb[p])) print "fixed", p, "rslo"
        if (made(la[p]) && !made(lb[p])) { print "REFUSED", p, "slo"; bad++ }
        else if (made(la[p]) && la[p] != lb[p]) { print "CHANGED", p, "slo"; bad++ }
        else if (!made(la[p]) && made(lb[p])) print "fixed", p, "slo"
      }
      for (p in inB) if (!(p in inA)) {
        if (made(rb[p])) print "new", p
        else { print "NEWFAIL", p; bad++ }
      }
      print "differences:", bad > "/dev/stderr"
      exit bad ? 1 : 0
    }' "$CMP_A/index.tsv" "$CMP_B/index.tsv" | sort
  rc=${PIPESTATUS[0]}
  exit "$rc"
fi

# ------------------------------------------------------------------ run
[ -n "$OUT" ] || die "--out <dir> is required (see --help)"
if [ -z "$ROOT" ]; then
  ROOT=$(cd "$(dirname "$0")/../../.." && pwd) || die "cannot find the repository root"
fi
ROOT=$(cd "$ROOT" && pwd) || die "bad --root"
# a relative --oshader or --dso-dir is the caller's: the script enters the root before it compiles
case "$OSHADER" in ""|/*) ;; *) OSHADER="$PWD/$OSHADER";; esac
case "$DSO_DIR" in ""|/*) ;; *) DSO_DIR="$PWD/$DSO_DIR";; esac
[ -n "$OSHADER" ] || OSHADER="$ROOT/build/src/oshader/oshader"
[ -x "$OSHADER" ] || die "oshader not found or not executable: $OSHADER"
[ -n "$DSO_DIR" ] || DSO_DIR="$ROOT/build/tests/plugins/shadeop"
mkdir -p "$OUT" || die "cannot create $OUT"
OUT=$(cd "$OUT" && pwd)
: > "$OUT/index.tsv"

SKIP_PREFIX="src/libshader/tests/fixtures/light_globals/"

sha() { shasum -a 256 "$1" | awk '{ print $1 }'; }

# first_message <log>
first_message() {
  local m
  m=$(grep -i -m1 'error' "$1" 2>/dev/null)
  [ -n "$m" ] || m=$(grep -v -m1 -e '^Compiling ' -e '^\.\.\. compiled ' -e '^$' "$1" 2>/dev/null)
  printf '%s' "$m" | tr '\t\r' '  ' | cut -c1-300
}

# dso_args <relpath>: the -I list a probe shader needs.
dso_args() {
  case "$1" in
    tests/plugins/shadeop/probe.sl)     echo "-I $DSO_DIR/missing_exec -I $DSO_DIR/has_exec";;
    tests/plugins/shadeop/probe_two.sl) echo "-I $DSO_DIR/legacy";;
    tests/plugins/shadeop/probe_args.sl|tests/plugins/shadeop/probe_void.sl|tests/plugins/shadeop/probe_init.sl)
                                        echo "-I $DSO_DIR/jit";;
    *) echo "";;
  esac
}

cd "$ROOT" || die "cannot enter $ROOT"
LOG=$(mktemp "${TMPDIR:-/tmp}/inventory.XXXXXX") || die "mktemp failed"
trap 'rm -f "$LOG"' EXIT

total=0
for top in shaders tests src examples; do
  [ -d "$top" ] || continue
  while IFS= read -r rel; do
    case "$rel" in "$SKIP_PREFIX"*) continue;; esac
    total=$((total + 1))
    dir=$OUT/$(dirname "$rel")
    name=$(basename "$rel" .sl)
    mkdir -p "$dir"
    # shellcheck disable=SC2046
    extra=$(dso_args "$rel")
    rm -f "$dir/$name.rslo" "$dir/$name.slo"

    # shellcheck disable=SC2086
    "$OSHADER" -q -I "$ROOT/shaders/includes" $extra -o "$dir/$name.rslo" "$rel" > "$LOG" 2>&1
    rc=$?
    msg=$(first_message "$LOG")
    rsha=-
    if [ "$rc" -eq 0 ] && [ -f "$dir/$name.rslo" ]; then rsha=$(sha "$dir/$name.rslo")
    else [ "$rc" -ne 0 ] || rc=4; rm -f "$dir/$name.rslo"; fi

    jrc=-; jsha=-
    if [ "$JIT" -eq 1 ]; then
      # shellcheck disable=SC2086
      "$OSHADER" -q --jit -I "$ROOT/shaders/includes" $extra -o "$dir/$name.slo" "$rel" > "$LOG" 2>&1
      jrc=$?
      if [ "$jrc" -eq 0 ] && [ -f "$dir/$name.slo" ]; then jsha=$(sha "$dir/$name.slo")
      else [ "$jrc" -ne 0 ] || jrc=4; rm -f "$dir/$name.slo"; fi
      [ -n "$msg" ] || msg=$(first_message "$LOG")
    fi
    printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$rel" "$rc" "$jrc" "$msg" "$rsha" "$jsha" >> "$OUT/index.tsv"
  done < <(find "$top" -name '*.sl' -type f | LC_ALL=C sort)
done

n=$(compiled "$OUT/index.tsv")
nj=$(awk -F'\t' '$3 == "0" { n++ } END { print n + 0 }' "$OUT/index.tsv")
echo "inventory: $total sources, $n compile to .rslo, $nj to .slo (index: $OUT/index.tsv)"
if [ -d "$DSO_DIR" ]; then echo "  DSO directories for the probe*.sl: $DSO_DIR"; else echo "  DSO directory $DSO_DIR is absent: the five tests/plugins/shadeop/probe*.sl will not compile"; fi
awk -F'\t' '$2 != "0" || ($3 != "0" && $3 != "-") { printf "  not compiled: %s (rslo %s, slo %s) %s\n", $1, $2, $3, $4 }' "$OUT/index.tsv"
[ -s "$OUT/index.tsv" ] || { echo "inventory.sh: no sources found under $ROOT" >&2; exit 2; }
[ "$n" -ge "$MIN" ] || { echo "inventory.sh: only $n shaders compiled (need $MIN)" >&2; exit 2; }
exit 0
