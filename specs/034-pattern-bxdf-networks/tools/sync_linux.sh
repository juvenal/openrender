#!/usr/bin/env bash
# Spec 034 (tasks.md T008): sync the worktree to the Linux validation tree and verify it. A deployment tool run by
# hand; it is never called by a test or a build step (it uses git ls-files to list the files to copy).
#
#   tools/sync_linux.sh [--remove <path>...]
#
# Copies every tracked and untracked-but-not-ignored file of the worktree to ${R} on ${H} with rsync (checksums, no
# delete), writes a manifest.sha256 on this machine, copies it and runs `sha256sum -c` on the host. --remove names
# retired files to delete on the host first (the sync never deletes). Only ${R} is touched: the script refuses to
# run if it is anything but the openrender-034 tree, or one of the other trees of the host. Every ssh and rsync names
# the host key alias (SSHO) so the address resolves to the known key. In zsh a host-path pair is written "${H}:path":
# $H:path is a modifier.
set -euo pipefail

: "${SSHO:?set SSHO to the ssh options of the Linux validation host (its host key alias)}"
: "${H:?set H to user@host of the Linux validation host}"
: "${R:?set R to the absolute path of the openrender-034 tree on the Linux validation host}"
case "${R}" in
    */openrender-034) ;;
    *) echo "sync_linux.sh: refusing to run against ${R}: not the openrender-034 tree" >&2; exit 2 ;;
esac
# Never another tree of the host: openrender, openrender-029, openrender-038, openrender-035, openrender-054 to -058, cellar, shrimp (nor another spec's tree).
case "${R}" in
    */openrender|*/openrender-029|*/openrender-038|*/openrender-054|*/openrender-056|*/openrender-057|*/openrender-058|*/openrender-035|*/cellar|*/shrimp)
        echo "sync_linux.sh: refusing to run against ${R}: a forbidden tree" >&2; exit 2 ;;
esac

WT="$(cd "$(dirname "$0")/../../.." && pwd)"
SNAP="${WT}/build/sync-034"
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
        # shellcheck disable=SC2086
        ssh ${SSHO} "${H}" "rm -f '${R}/${p}'"
    done
fi

# files.list: NUL separated, only files that exist in the worktree (a staged deletion is not synced)
git -C "${WT}" ls-files -z --cached --others --exclude-standard | while IFS= read -r -d '' f; do
    if [ -f "${WT}/${f}" ] || [ -L "${WT}/${f}" ]; then printf '%s\0' "${f}"; fi
done > "${SNAP}/files.list"
n=$(tr -cd '\0' < "${SNAP}/files.list" | wc -c | tr -d ' ')

( cd "${WT}" && xargs -0 shasum -a 256 < "${SNAP}/files.list" > "${SNAP}/manifest.sha256" )

# shellcheck disable=SC2086
ssh ${SSHO} "${H}" "mkdir -p '${R}'"
rsync -e "ssh ${SSHO}" -rlpc -0 --files-from="${SNAP}/files.list" "${WT}/" "${H}:${R}/"
rsync -e "ssh ${SSHO}" -c "${SNAP}/manifest.sha256" "${H}:${R}/manifest.sha256"
# shellcheck disable=SC2086
ssh ${SSHO} "${H}" "cd '${R}' && sha256sum -c --quiet manifest.sha256" && echo "sync_linux.sh: ${n} files synced and verified on ${H}"
