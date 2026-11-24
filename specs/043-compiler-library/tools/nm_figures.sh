#!/usr/bin/env bash
# Spec 043 (tasks.md T012): the `nm` figures of research "Measured starting point", the "before" of Compiler_SymbolTable.
#
#   nm_figures.sh <build dir>
#
# Prints: the global symbols the shared libshader_compiler exports, how many of them libRSLRuntime and libRSLInfo export too,
# the globals the static libshader_compiler.a defines and how many collide with libRSLRuntime's exports, and the weak
# std::piecewise_construct. Platform-neutral: macOS (`nm -gU`, a leading underscore) or Linux (`nm -D --defined-only` for a
# shared library, `nm -g --defined-only` for the archive). Fails on a missing or empty input (gotcha 43).
set -u
export LC_ALL=C
B="${1:?build dir}"
S=$(uname -s)
# the real files (not the symlinks): <name>.1.0.0.dylib on macOS, <name>.so.1.0.0 on Linux
real() { find "${B}/src" \( -name "$1.[0-9]*.[0-9]*.[0-9]*.dylib" -o -name "$1.so.[0-9]*.[0-9]*.[0-9]*" \) -type f | head -1; }
COMP=$(real libRSLCompile); [ -n "${COMP}" ] || COMP=$(real libshader_compiler)   # libshader_compiler before spec 043 Phase 1
RUNT=$(real libRSLRuntime)
INFO=$(real libRSLInfo)
ARCH=$(find "${B}/src" \( -name 'libRSLCompile.a' -o -name 'libshader_compiler.a' \) -type f | head -1)   # a symlink to libRSLCompile.a is not a regular file
for v in COMP RUNT INFO ARCH; do
    [ -n "${!v}" ] && [ -s "${!v}" ] || { echo "nm_figures.sh: ${v} not found under ${B}/src" >&2; exit 2; }
done
T=$(mktemp -d "${TMPDIR:-/tmp}/nmfig.XXXXXX")
if [ "${S}" = "Darwin" ]; then
    expsh() { nm -gU "$1" 2>/dev/null | awk 'NF >= 3 && $2 ~ /^[TDSBCAtdsb]$/ { print $3 }' | sort -u; }
    # since Phase 1 the archive's objects are hidden ("private external"): -gU shows only the visible ones, so -m is read too
    exparch() { nm -gUm "$1" 2>/dev/null | awk '/^[0-9a-f]+ \(.*\) (private )?external / { print $NF }' | sort -u; }
    weakarch() { nm -gU "$1" 2>/dev/null | awk 'NF == 3 && $2 ~ /^[WVwv]$/ { print $3 }' | sort -u; }
    # on macOS a weak definition prints as "W" in nm's -m form only; take the -m listing for weak
    weakm() { nm -gUm "$1" 2>/dev/null | grep -c 'weak external.*piecewise_construct'; }
else
    expsh() { nm -D --defined-only "$1" 2>/dev/null | awk 'NF >= 3 { print $3 }' | sort -u; }
    exparch() { nm -g --defined-only "$1" 2>/dev/null | awk 'NF == 3 && $2 ~ /^[TDBCRSGA]$/ { print $3 }' | sort -u; }
    weakarch() { nm -g --defined-only "$1" 2>/dev/null | awk 'NF == 3 && $2 ~ /^[WVwv]$/ { print $3 }' | sort -u; }
    weakm() { nm -g --defined-only -C "$1" 2>/dev/null | grep -c ' [WVwv] .*piecewise_construct'; }
fi
expsh "${COMP}" > "${T}/comp.txt"; expsh "${RUNT}" > "${T}/runt.txt"; expsh "${INFO}" > "${T}/info.txt"
exparch "${ARCH}" > "${T}/arch.txt"
for f in comp runt info arch; do [ -s "${T}/${f}.txt" ] || { echo "nm_figures.sh: no symbols read for ${f}" >&2; exit 2; }; done
echo "shared compiler : ${COMP}"
echo "runtime         : ${RUNT}"
echo "info            : ${INFO}"
echo "static archive  : ${ARCH}"
echo "exported by the shared libshader_compiler: $(wc -l < "${T}/comp.txt" | tr -d ' ')"
echo "  also exported by libRSLRuntime: $(comm -12 "${T}/comp.txt" "${T}/runt.txt" | wc -l | tr -d ' ')"
echo "  also exported by libRSLInfo   : $(comm -12 "${T}/comp.txt" "${T}/info.txt" | wc -l | tr -d ' ')"
echo "  of which names containing rslo (the parser globals, C and mangled)    : $(grep -c 'rslo' "${T}/comp.txt")"
echo "defined global by the static libshader_compiler.a: $(wc -l < "${T}/arch.txt" | tr -d ' ')"
echo "  colliding with libRSLRuntime's exports: $(comm -12 "${T}/arch.txt" "${T}/runt.txt" | wc -l | tr -d ' ')"
echo "    of which rslo* globals: $(comm -12 "${T}/arch.txt" "${T}/runt.txt" | grep -c 'rslo')"
echo "    others: $(comm -12 "${T}/arch.txt" "${T}/runt.txt" | grep -v 'rslo' | tr '\n' ' ')"
echo "archive members that define the weak std::piecewise_construct: $(weakm "${ARCH}")"
if [ "${S}" = "Darwin" ]; then pc=$(nm -gU "${ARCH}" 2>/dev/null); else pc=$(nm -g --defined-only "${ARCH}" 2>/dev/null); fi
echo "piecewise_construct lines by nm type letter (raw): $(printf '%s\n' "${pc}" | grep piecewise_construct | awk '{print $2}' | sort | uniq -c | tr '\n' ' ')"
echo "rslo names exported by the shared compiler but not in (static archive and libRSLRuntime): $(comm -12 "${T}/comp.txt" "${T}/runt.txt" | grep rslo | comm -23 - <(comm -12 "${T}/arch.txt" "${T}/runt.txt" | grep rslo) | tr '\n' ' ')"
echo "rslo names exported by the shared compiler but not defined in the static archive: $(grep rslo "${T}/comp.txt" | comm -23 - "${T}/arch.txt" | tr '\n' ' ')"
echo "rslo names defined in the static archive but not exported by libRSLRuntime: $(grep rslo "${T}/arch.txt" | comm -23 - "${T}/runt.txt" | tr '\n' ' ')"
