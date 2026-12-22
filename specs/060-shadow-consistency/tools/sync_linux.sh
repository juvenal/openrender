#!/usr/bin/env bash
# Spec 060 (tasks.md T163, T164): sync the worktree (or the starting tree) to the Linux validation tree and verify it.
#
#   tools/sync_linux.sh [--remove <path>...]      the final tree: every tracked and untracked-but-not-ignored file of the worktree
#   tools/sync_linux.sh --baseline [<hash>]       the starting tree: `git archive` of <hash> (default: master 13f58c75, the baseline of validation.md),
#                                                 without .specify/ and specs/060-shadow-consistency, extracted over ${R}
#
# Copies to ${R} on the host with rsync (checksums, no delete; the baseline mode with tar over ssh), writes a manifest.sha256 on this
# machine, copies it, and runs `sha256sum -c` on the host: a copy that reports success is not evidence, the check is. --remove names
# retired files to delete on the host first (the sync never deletes). Only ${R} is touched: this script refuses to run if it is
# anything but the 060 tree. The host is reached as ${H} with the ssh options ${SSHO} (the host key alias); H, SSHO and R come from the environment.
# In zsh a host-path pair is written "${H}:path": $H:path is a modifier.
set -euo pipefail

: "${H:?set H to user@host of the Linux validation host}"
: "${SSHO:?set SSHO to the ssh options of the Linux validation host (its host key alias)}"
HOST="${H}"
: "${R:?set R to the absolute path of the openrender-060 tree on the Linux validation host}"
case "${R}" in
    */openrender-060) ;;
    *) echo "sync_linux.sh: refusing to run against ${R}: not the openrender-060 tree" >&2; exit 2 ;;
esac
# Never another tree of the host: openrender, cellar, shrimp, openrender-029, openrender-038, openrender-057 (nor another spec's tree).
case "${R}" in
    */openrender|*/cellar|*/shrimp|*/openrender-029|*/openrender-038|*/openrender-057)
        echo "sync_linux.sh: refusing to run against ${R}: a forbidden tree" >&2; exit 2 ;;
esac

WT="$(cd "$(dirname "$0")/../../.." && pwd)"
SNAP="${WT}/build/sync-060"
mkdir -p "${SNAP}"
RSH="ssh ${SSHO}"

if [ "${1:-}" = "--baseline" ]; then
    HASH="${2:-13f58c75}"
    ssh ${SSHO} "${H}" "df -m /home | tail -1" | awk '{ if ($4 < 2048) { print "sync_linux.sh: /home has " $4 " MB free: below 2 GB, stopping" > "/dev/stderr"; exit 3 } }'
    ssh ${SSHO} "${H}" "mkdir -p '${R}'"
    git -C "${WT}" archive --format=tar "${HASH}" -- . ':(exclude).specify' ':(exclude)specs/060-shadow-consistency' | ssh ${SSHO} "${H}" "tar -x -C '${R}'"
    # the manifest comes from the archive's own bytes, not from the working tree
    TMP="$(mktemp -d)"
    git -C "${WT}" archive --format=tar "${HASH}" -- . ':(exclude).specify' ':(exclude)specs/060-shadow-consistency' | tar -x -C "${TMP}"
    ( cd "${TMP}" && find . -type f -print0 | sort -z | xargs -0 shasum -a 256 ) > "${SNAP}/manifest-base.sha256"
    rm -rf "${TMP}"
    rsync -c -e "${RSH}" "${SNAP}/manifest-base.sha256" "${H}:${R}/manifest.sha256"
    n=$(wc -l < "${SNAP}/manifest-base.sha256" | tr -d ' ')
    ssh ${SSHO} "${H}" "cd '${R}' && sha256sum -c --quiet manifest.sha256" && echo "sync_linux.sh: starting tree ${HASH}: ${n} files extracted and verified on ${H}"
    exit 0
fi

removals=()
if [ "${1:-}" = "--remove" ]; then
    shift
    removals=("$@")
fi

ssh ${SSHO} "${H}" "df -m /home | tail -1" | awk '{ if ($4 < 2048) { print "sync_linux.sh: /home has " $4 " MB free: below 2 GB, stopping" > "/dev/stderr"; exit 3 } }'

if [ "${#removals[@]}" -gt 0 ]; then
    for p in "${removals[@]}"; do
        case "${p}" in
            /*|*..*) echo "sync_linux.sh: refusing to remove ${p}" >&2; exit 2 ;;
        esac
        ssh ${SSHO} "${H}" "rm -f '${R}/${p}'"
    done
fi

# files.list: NUL separated, only files that exist in the worktree (a staged deletion is not synced)
git -C "${WT}" ls-files -z --cached --others --exclude-standard | while IFS= read -r -d '' f; do
    if [ -f "${WT}/${f}" ] || [ -L "${WT}/${f}" ]; then printf '%s\0' "${f}"; fi
done > "${SNAP}/files.list"
n=$(tr -cd '\0' < "${SNAP}/files.list" | wc -c | tr -d ' ')

( cd "${WT}" && xargs -0 shasum -a 256 < "${SNAP}/files.list" > "${SNAP}/manifest.sha256" )

ssh ${SSHO} "${H}" "mkdir -p '${R}'"
rsync -rlpc -0 -e "${RSH}" --files-from="${SNAP}/files.list" "${WT}/" "${H}:${R}/"
rsync -c -e "${RSH}" "${SNAP}/manifest.sha256" "${H}:${R}/manifest.sha256"
ssh ${SSHO} "${H}" "cd '${R}' && sha256sum -c --quiet manifest.sha256" && echo "sync_linux.sh: ${n} files synced and verified on ${H}"
