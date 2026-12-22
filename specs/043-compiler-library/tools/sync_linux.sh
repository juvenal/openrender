#!/usr/bin/env bash
# Spec 043 (tasks.md T009): sync the worktree to the Linux validation tree and verify it.
#
#   tools/sync_linux.sh [--remove <path>...]
#
# Copies every tracked and untracked-but-not-ignored file of the worktree to ${R} on ${H} with rsync (checksums, no
# delete), writes a manifest.sha256 on this machine, copies it, and runs `sha256sum -c` on the host. --remove names
# retired files to delete on the host first (the sync never deletes). Only ${R} is touched: this script refuses to run
# if it is anything but the 043 tree. Every ssh and rsync names the host key alias. In zsh a host-path pair is written
# "${H}:path": $H:path is a modifier.
set -euo pipefail

: "${H:?set H to user@host of the Linux validation host}"
: "${R:?set R to the absolute path of the openrender-043 tree on the Linux validation host}"
: "${SSHO:?set SSHO to the ssh options of the Linux validation host (its host key alias)}"
SSH_OPTS="${SSHO}"

# Never another tree of the host: openrender, cellar, shrimp, openrender-029, openrender-038, or any other openrender-NNN.
case "${R}" in
    */openrender|*/cellar|*/shrimp|*/openrender-029|*/openrender-038)
        echo "sync_linux.sh: refusing to run against ${R}: a forbidden tree" >&2; exit 2 ;;
esac
case "${R}" in
    */openrender-043) ;;
    *) echo "sync_linux.sh: refusing to run against ${R}: not the openrender-043 tree" >&2; exit 2 ;;
esac

WT="$(cd "$(dirname "$0")/../../.." && pwd)"
SNAP="${WT}/build/sync-043"
mkdir -p "${SNAP}"

removals=()
if [ "${1:-}" = "--remove" ]; then
    shift
    removals=("$@")
fi

if [ "${#removals[@]}" -gt 0 ]; then
    for p in "${removals[@]}"; do
        case "${p}" in
            /*|*..*) echo "sync_linux.sh: refusing to remove ${p}" >&2; exit 2 ;;
        esac
        ssh ${SSH_OPTS} "${H}" "rm -f '${R}/${p}'"
    done
fi

# files.list: NUL separated, only files that exist in the worktree (a staged deletion is not synced)
git -C "${WT}" ls-files -z --cached --others --exclude-standard | while IFS= read -r -d '' f; do
    if [ -f "${WT}/${f}" ] || [ -L "${WT}/${f}" ]; then printf '%s\0' "${f}"; fi
done > "${SNAP}/files.list"
n=$(tr -cd '\0' < "${SNAP}/files.list" | wc -c | tr -d ' ')

( cd "${WT}" && xargs -0 shasum -a 256 < "${SNAP}/files.list" > "${SNAP}/manifest.sha256" )

ssh ${SSH_OPTS} "${H}" "mkdir -p '${R}'"
rsync -rlpc -0 -e "ssh ${SSH_OPTS}" --files-from="${SNAP}/files.list" "${WT}/" "${H}:${R}/"
rsync -c -e "ssh ${SSH_OPTS}" "${SNAP}/manifest.sha256" "${H}:${R}/manifest.sha256"
ssh ${SSH_OPTS} "${H}" "cd '${R}' && sha256sum -c --quiet manifest.sha256" && echo "sync_linux.sh: ${n} files synced and verified on ${H}"
