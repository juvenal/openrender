#!/usr/bin/env bash
# Spec 043 (tasks.md T013; O-21, SC-013): count the preprocessor errors the UNCHANGED oshader reports today.
#
#   count_pp_errors.sh <oshader> <repo root> <scratch dir>
#
# Compiles every .sl under shaders/ (include directory shaders/includes, as CMake/CompileShader.cmake does) and every other
# .sl that a test or example compiles (under tests/, examples/ and src/libshader/tests/; the include directories are
# shaders/includes and the source's own directory), in .rslo and with --jit, into the scratch directory, and prints a table
# (file, format, exit status, number of lines that contain "Error:") followed by every "Error:" line and a summary.
# A preprocessor error and a compile error print the same "file(line) Error: text" form, so a hit is classified by hand: a
# file that exits 0 yet prints "Error:" can only have a preprocessor error; a file that exits non-zero is listed for review.
# tests/rslcompile/ is excluded: its corpus and fixtures carry deliberate errors. No git; a find and a loop. Expected count: 0.
set -u
OSHADER="${1:?oshader}"
ROOT="${2:?repo root}"
SCR="${3:?scratch dir}"
[ -x "${OSHADER}" ] || { echo "count_pp_errors.sh: ${OSHADER} is not executable" >&2; exit 2; }
[ -d "${ROOT}/shaders" ] || { echo "count_pp_errors.sh: ${ROOT}/shaders is not a directory" >&2; exit 2; }
mkdir -p "${SCR}"
cd "${ROOT}" || exit 2

files=()
while IFS= read -r f; do files+=("$f"); done < <(find shaders -name '*.sl' | sort)
n_shaders=${#files[@]}
while IFS= read -r f; do files+=("$f"); done < <(find tests examples src/libshader/tests -name '*.sl' -not -path 'tests/rslcompile/*' 2>/dev/null | sort)
[ "${n_shaders}" -gt 0 ] || { echo "count_pp_errors.sh: no shader found" >&2; exit 2; }

total_err=0; total_runs=0; nonzero=0; exit0_err=0
log="${SCR}/errors.txt"; : > "${log}"
printf '%s\t%s\t%s\t%s\n' file format exit error_lines
for f in "${files[@]}"; do
    dir="$(dirname "$f")"
    for fmt in rslo jit; do
        if [ "${fmt}" = "jit" ]; then out="${SCR}/out.slo"; opt=(--jit); else out="${SCR}/out.rslo"; opt=(); fi
        rm -f "${out}"
        SHADERS_INCLUDE="${ROOT}/shaders/includes:${dir}" "${OSHADER}" ${opt[@]+"${opt[@]}"} -o "${out}" "$f" > "${SCR}/stdout.txt" 2> "${SCR}/stderr.txt"
        rc=$?
        n=$(cat "${SCR}/stdout.txt" "${SCR}/stderr.txt" | grep -c 'Error:')
        printf '%s\t%s\t%s\t%s\n' "$f" "${fmt}" "${rc}" "${n}"
        if [ "${n}" -gt 0 ]; then
            cat "${SCR}/stdout.txt" "${SCR}/stderr.txt" | grep 'Error:' | sed "s|^|[$f $fmt exit=${rc}] |" >> "${log}"
            total_err=$((total_err + n))
            [ "${rc}" -eq 0 ] && exit0_err=$((exit0_err + n))
        fi
        [ "${rc}" -ne 0 ] && nonzero=$((nonzero + 1))
        total_runs=$((total_runs + 1))
    done
done
echo
echo "--- Error: lines"
cat "${log}"
echo "--- summary"
echo "sources: ${#files[@]} (${n_shaders} under shaders/), runs: ${total_runs}"
echo "runs with a non-zero exit status: ${nonzero}"
echo "Error: lines in all runs: ${total_err}"
echo "Error: lines in runs that exit 0 (preprocessor errors for certain): ${exit0_err}"
