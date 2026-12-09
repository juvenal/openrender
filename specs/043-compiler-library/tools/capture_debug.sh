#!/usr/bin/env bash
# Spec 043 (tasks.md T019, O-9): what `oshader -d debug` prints for one shipped shader that includes headers.
#
#   capture_debug.sh before|after [oshader]
#
# Writes specs/043-compiler-library/tools/debug_<before|after>_<platform>.txt (two runs: stdout, stderr and exit status, paths relative to
# the worktree root, the scratch directory shown as <SCRATCH>). `before` is captured on the unchanged tree; Phase 1 removes the
# preprocessor's 26 LOG_DEBUG traces (O-9) and captures `after` for the maintainer's review. No test compares either file.
set -u
MODE="${1:?before|after}"
case "${MODE}" in before|after) ;; *) echo "capture_debug.sh: mode must be before or after" >&2; exit 2 ;; esac
HERE="$(cd "$(dirname "$0")" && pwd)"
WT="$(cd "${HERE}/../../.." && pwd)"
OSHADER="${2:-${WT}/build/src/oshader/oshader}"
[ -x "${OSHADER}" ] || { echo "capture_debug.sh: ${OSHADER} is not executable" >&2; exit 2; }
case "$(uname -s)" in Darwin) PLATFORM=macos ;; *) PLATFORM=linux ;; esac
OUT="${HERE}/debug_${MODE}_${PLATFORM}.txt"
SHADER=shaders/cel.sl
[ -f "${WT}/${SHADER}" ] || { echo "capture_debug.sh: ${WT}/${SHADER} is missing" >&2; exit 2; }
SCR="$(mktemp -d "${WT}/build/debug-capture.XXXXXX")" || exit 2
cd "${WT}" || exit 2
# The logging layer prints a trace only when ORENDER_INSTR_LEVEL is set (logging.h: `_log_enabled`), so `-d debug` alone prints
# none today; both forms are recorded. Timestamps, pointer values and the build-time absolute path of a trace's __FILE__ are normalized.
norm() { LC_ALL=C sed -e "s|${SCR}|<SCRATCH>|g" -e "s|${WT}|<WT>|g" -e 's|^\[[0-9:.]*\] |[T] |' -e 's|0x[0-9a-f][0-9a-f]*|0xPTR|g'; }
: > "${OUT}"
for variant in plain instr; do
    if [ "${variant}" = "instr" ]; then
        SHADERS_INCLUDE=shaders/includes ORENDER_INSTR_LEVEL=debug "${OSHADER}" -d debug -o "${SCR}/out.rslo" "${SHADER}" > "${SCR}/stdout.txt" 2> "${SCR}/stderr.txt"
        label="ORENDER_INSTR_LEVEL=debug oshader -d debug"
    else
        SHADERS_INCLUDE=shaders/includes "${OSHADER}" -d debug -o "${SCR}/out.rslo" "${SHADER}" > "${SCR}/stdout.txt" 2> "${SCR}/stderr.txt"
        label="oshader -d debug"
    fi
    rc=$?
    {
        echo "### ${label} -o <SCRATCH>/out.rslo ${SHADER} (SHADERS_INCLUDE=shaders/includes): exit ${rc}"
        echo "--- stdout"
        norm < "${SCR}/stdout.txt"
        echo "--- stderr"
        norm < "${SCR}/stderr.txt"
    } >> "${OUT}"
done
[ -s "${SCR}/out.rslo" ] || { echo "capture_debug.sh: no object was written" >&2; exit 2; }
echo "capture_debug.sh: wrote ${OUT} ($(wc -l < "${OUT}" | tr -d ' ') lines, exit ${rc})"
