#!/usr/bin/env bash
# Spec 059 (tasks.md T096): put a clean export of the baseline commit on the Linux host and verify it.
#
#   tools/export_linux_base.sh [<commit>]        (default f2239f76, master as merged into the branch)
#
# `git archive <commit>` is piped over ssh into ${R}, so no spec 059 file and no working-tree change is in it; a sha256 manifest of the
# export is made here (from a scratch extraction), copied over and checked with `sha256sum -c` on the host (a copy that reports
# success is not evidence). Only the openrender-059-base tree is touched: the script refuses any other, and refuses a non-empty
# ${R} (the export is made once into an empty directory). In zsh a host-path pair is written "${H}:path": $H:path is a modifier.
set -euo pipefail

: "${H:?set H to user@host of the Linux validation host}"
: "${R:?set R to the absolute path of the openrender-059-base tree on the Linux validation host}"
COMMIT="${1:-f2239f76}"
if [ "${R#/}" = "${R}" ] || [ "$(basename "${R}")" != "openrender-059-base" ]; then
    echo "export_linux_base.sh: refusing to run against ${R}: not the openrender-059-base tree" >&2; exit 2
fi
case "${R}" in
    */openrender|*/cellar|*/shrimp|*/openrender-029|*/openrender-038|*/openrender-059) 
        echo "export_linux_base.sh: refusing to run against ${R}: a forbidden tree" >&2; exit 2 ;;
esac

WT="$(cd "$(dirname "$0")/../../.." && pwd)"
SNAP="${WT}/build/export-059-base"
mkdir -p "${SNAP}"
git -C "${WT}" rev-parse --verify "${COMMIT}^{commit}" >/dev/null

if ssh "${H}" "test -e '${R}' && [ -n \"\$(ls -A '${R}')\" ]"; then
    echo "export_linux_base.sh: ${R} exists and is not empty: not overwriting" >&2; exit 2
fi
ssh "${H}" "mkdir -p '${R}'"
git -C "${WT}" archive "${COMMIT}" | ssh "${H}" "tar -x -C '${R}'"

# the manifest, from a scratch extraction on this machine
SCR="${SNAP}/extract"
rm -rf "${SCR:?}" && mkdir -p "${SCR}"
git -C "${WT}" archive "${COMMIT}" | tar -x -C "${SCR}"
( cd "${SCR}" && find . -type f -print0 | sort -z | xargs -0 shasum -a 256 ) > "${SNAP}/manifest.sha256"
n=$(wc -l < "${SNAP}/manifest.sha256" | tr -d ' ')
rsync -c "${SNAP}/manifest.sha256" "${H}:${R}/../openrender-059-base.manifest.sha256"
ssh "${H}" "cd '${R}' && sha256sum -c --quiet ../openrender-059-base.manifest.sha256" && echo "export_linux_base.sh: ${n} files of ${COMMIT} exported and verified on ${H}"
