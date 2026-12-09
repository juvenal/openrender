#!/usr/bin/env bash
# Spec 043 (tasks.md T014; SC-008, research R20, O-12): the resident-set growth of the UNCHANGED oshader compiling one source
# N times in one process (one path repeated on the command line; objects are written into the scratch directory).
#
#   measure_repeat_memory.sh <oshader> <source.sl> <include dir> <scratch dir> <label> [N...]       (default N: 10 100 1000)
#
# Prints, for each N, the maximum resident set size in KB (`/usr/bin/time -l` on macOS, `-v` on Linux), the exit status of the
# run and the growth against the previous N. The caller decides which source (a shipped shader, a preprocessor-failing source
# that still compiles on, ...); oshader stops at the FIRST source that fails to compile (its loop ends on a compile error), so a
# parse-error source cannot be repeated and appears once only.
set -u
OSHADER="${1:?oshader}"; SRC="${2:?source}"; INC="${3:?include dir}"; SCR="${4:?scratch dir}"; LABEL="${5:?label}"
shift 5
NS=("$@"); [ "${#NS[@]}" -gt 0 ] || NS=(10 100 1000)
[ -x "${OSHADER}" ] || { echo "measure_repeat_memory.sh: ${OSHADER} is not executable" >&2; exit 2; }
[ -f "${SRC}" ] || { echo "measure_repeat_memory.sh: ${SRC} is not a file" >&2; exit 2; }
mkdir -p "${SCR}"
SRC="$(cd "$(dirname "${SRC}")" && pwd)/$(basename "${SRC}")"
INC="$(cd "${INC}" && pwd)"
cd "${SCR}" || exit 2
case "$(uname -s)" in
    Darwin) TIMEFLAGS=(-l) ;;
    *) TIMEFLAGS=(-v) ;;
esac
prev=""
echo "# ${LABEL}: ${SRC}"
for n in "${NS[@]}"; do
    args=()
    i=0
    while [ "${i}" -lt "${n}" ]; do args+=("${SRC}"); i=$((i + 1)); done
    tf="${SCR}/time-${LABEL}-${n}.txt"
    SHADERS_INCLUDE="${INC}" /usr/bin/time "${TIMEFLAGS[@]}" -o "${tf}" "${OSHADER}" "${args[@]}" > /dev/null 2> "${SCR}/stderr-${LABEL}-${n}.txt"
    rc=$?
    if [ "$(uname -s)" = "Darwin" ]; then
        kb=$(awk '/maximum resident set size/ { printf "%d", $1 / 1024 }' "${tf}")
    else
        kb=$(awk -F: '/Maximum resident set size/ { gsub(/ /, "", $2); print $2 }' "${tf}")
    fi
    [ -n "${kb}" ] || { echo "measure_repeat_memory.sh: no resident-set figure in ${tf}" >&2; exit 2; }
    compiled=$(grep -c '^\.\.\. compiled' "${SCR}/stderr-${LABEL}-${n}.txt")
    if [ -n "${prev}" ]; then growth=$((kb - prev)); else growth="-"; fi
    echo "N=${n} exit=${rc} compiled=${compiled} maxrss_kb=${kb} growth_vs_previous_kb=${growth}"
    prev="${kb}"
done
