#!/usr/bin/env bash
# Spec 052 (tasks.md T021): sync the worktree (or the starting tree) to the Linux validation tree and verify it. Copied from spec 060's tool.
#
#   tools/sync_linux.sh --baseline <commit>       the starting tree: `git archive` of <commit> (REQUIRED, no default: no hash is written into this script),
#                                                 without .specify/ (except .specify/memory, which tests/architecture/check_imageio_amendment.cmake reads) and specs/052-shading-runtime-library, extracted over ${R}
#   tools/sync_linux.sh --tools                   only specs/052-shading-runtime-library/tools/oracle.py and oracle/excluded-scenes.txt, to the host tree
#                                                 (the baseline export leaves the spec directory out and the byte oracle must run there)
#   tools/sync_linux.sh --fetch <remote> <local>  copy one file of the host tree (a path relative to ${R}) to <local> on this machine
#   tools/sync_linux.sh [--remove <path>...]      the final tree: every tracked and untracked-but-not-ignored file of the worktree
#
# Copies to ${R} on the host with rsync (checksums, no delete; the baseline mode with tar over ssh), writes a manifest.sha256 on this
# machine, copies it, and runs `sha256sum -c` on the host: a copy that reports success is not evidence, the check is. --remove names
# retired files to delete on the host first (the sync never deletes). Only ${R} is touched: this script refuses to run if it is
# anything but the 052 tree. Every mode checks that /home has 2 GB free or more before it copies. The host is reached as
# ${H} with the ssh options ${SSHO} (the host key alias); H, SSHO and R come from the environment. In zsh a host-path pair is written "${H}:path":
# $H:path is a modifier.
set -euo pipefail

: "${H:?set H to user@host of the Linux validation host}"
: "${SSHO:?set SSHO to the ssh options of the Linux validation host (its host key alias)}"
HOST="${H}"
R="${SYNC_LINUX_R:-${R:-}}"
: "${R:?set R (or SYNC_LINUX_R) to the absolute path of the openrender-052 tree on the Linux validation host}"
case "${R}" in
    */openrender-052) ;;
    *) echo "sync_linux.sh: refusing to run against ${R}: not the openrender-052 tree" >&2; exit 2 ;;
esac
# Never another tree of the host: openrender, cellar, shrimp, openrender-029, openrender-038, openrender-057, openrender-060 (nor another spec's tree).
case "${R}" in
    */openrender|*/cellar|*/shrimp|*/openrender-029|*/openrender-038|*/openrender-057|*/openrender-060)
        echo "sync_linux.sh: refusing to run against ${R}: a forbidden tree" >&2; exit 2 ;;
esac

WT="$(cd "$(dirname "$0")/../../.." && pwd)"
SNAP="${WT}/build/sync-052"
SPECDIR="specs/052-shading-runtime-library"
mkdir -p "${SNAP}"
RSH="ssh ${SSHO}"

check_disk() {
    local free
    free="$(ssh ${SSHO} "${H}" "df -m /home | tail -1" | awk '{ print $4 }')"
    case "${free}" in
        ''|*[!0-9]*) echo "sync_linux.sh: could not read the free space of /home (got '${free}'): stopping" >&2; exit 3 ;;
    esac
    if [ "${free}" -lt 2048 ]; then
        echo "sync_linux.sh: /home has ${free} MB free: below 2 GB, stopping" >&2
        exit 3
    fi
}

if [ "${1:-}" = "--baseline" ]; then
    HASH="${2:-}"
    if [ -z "${HASH}" ]; then
        echo "sync_linux.sh: --baseline needs the commit to export (the baseline of validation.md)" >&2
        exit 2
    fi
    check_disk
    ssh ${SSHO} "${H}" "mkdir -p '${R}'"
    git -C "${WT}" archive --format=tar "${HASH}" -- . ":(exclude).specify/extensions" ":(exclude).specify/integrations" ":(exclude).specify/scripts" ":(exclude).specify/templates" ":(exclude).specify/workflows" ":(exclude).specify/.gitignore" ":(exclude).specify/extensions.yml" ":(exclude).specify/feature.json" ":(exclude).specify/init-options.json" ":(exclude).specify/integration.json" ":(exclude)${SPECDIR}" | ssh ${SSHO} "${H}" "tar -x -C '${R}'"
    # the manifest comes from the archive's own bytes, not from the working tree
    TMP="$(mktemp -d)"
    git -C "${WT}" archive --format=tar "${HASH}" -- . ":(exclude).specify/extensions" ":(exclude).specify/integrations" ":(exclude).specify/scripts" ":(exclude).specify/templates" ":(exclude).specify/workflows" ":(exclude).specify/.gitignore" ":(exclude).specify/extensions.yml" ":(exclude).specify/feature.json" ":(exclude).specify/init-options.json" ":(exclude).specify/integration.json" ":(exclude)${SPECDIR}" | tar -x -C "${TMP}"
    ( cd "${TMP}" && find . -type f -print0 | sort -z | xargs -0 shasum -a 256 ) > "${SNAP}/manifest-base.sha256"
    rm -rf "${TMP}"
    rsync -c -e "${RSH}" "${SNAP}/manifest-base.sha256" "${H}:${R}/manifest.sha256"
    n=$(wc -l < "${SNAP}/manifest-base.sha256" | tr -d ' ')
    ssh ${SSHO} "${H}" "cd '${R}' && sha256sum -c --quiet manifest.sha256" && echo "sync_linux.sh: starting tree ${HASH}: ${n} files extracted and verified on ${H}"
    exit 0
fi

if [ "${1:-}" = "--tools" ]; then
    check_disk
    ssh ${SSHO} "${H}" "mkdir -p '${R}/${SPECDIR}/tools' '${R}/${SPECDIR}/oracle'"
    rsync -c -e "${RSH}" "${WT}/${SPECDIR}/tools/oracle.py" "${H}:${R}/${SPECDIR}/tools/oracle.py"
    rsync -c -e "${RSH}" "${WT}/${SPECDIR}/oracle/excluded-scenes.txt" "${H}:${R}/${SPECDIR}/oracle/excluded-scenes.txt"
    ( cd "${WT}" && shasum -a 256 "${SPECDIR}/tools/oracle.py" "${SPECDIR}/oracle/excluded-scenes.txt" ) > "${SNAP}/manifest-tools.sha256"
    rsync -c -e "${RSH}" "${SNAP}/manifest-tools.sha256" "${H}:${R}/manifest-tools.sha256"
    ssh ${SSHO} "${H}" "cd '${R}' && sha256sum -c --quiet manifest-tools.sha256" && echo "sync_linux.sh: oracle tools copied and verified on ${H}"
    exit 0
fi

if [ "${1:-}" = "--fetch" ]; then
    REMOTE="${2:-}"
    LOCAL="${3:-}"
    if [ -z "${REMOTE}" ] || [ -z "${LOCAL}" ]; then
        echo "sync_linux.sh: --fetch needs <remote path relative to ${R}> and <local path>" >&2
        exit 2
    fi
    case "${REMOTE}" in
        /*|*..*) echo "sync_linux.sh: refusing to fetch ${REMOTE}" >&2; exit 2 ;;
    esac
    mkdir -p "$(dirname "${LOCAL}")"
    rsync -c -e "${RSH}" "${H}:${R}/${REMOTE}" "${LOCAL}"
    want="$(ssh ${SSHO} "${H}" "sha256sum '${R}/${REMOTE}'" | awk '{ print $1 }')"
    got="$(shasum -a 256 "${LOCAL}" | awk '{ print $1 }')"
    [ -n "${want}" ] && [ "${want}" = "${got}" ] && echo "sync_linux.sh: fetched ${REMOTE} to ${LOCAL} (sha256 ${got})" || { echo "sync_linux.sh: fetch of ${REMOTE} did not verify" >&2; exit 1; }
    exit 0
fi

removals=()
if [ "${1:-}" = "--remove" ]; then
    shift
    removals=("$@")
fi

check_disk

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
