#!/usr/bin/env bash
# The steps of .github/workflows/nightly.yml that talk to GitHub.
#   nightly.sh plan     decide whether to build, and under which version
#   nightly.sh publish  publish ./packages as a prerelease and delete all but the newest 14 nightlies
#   nightly.sh report   open or update the issue about a failed nightly
#   GH_TOKEN, GH_REPO, SHA  set by the workflow; DRY_RUN, TAG, RUN_URL and RESULTS for the steps that use them
set -euo pipefail

keep=14
issue_title="Nightly build failed"
nightly_tag='^v[0-9]+\.[0-9]+\.[0-9]+-nightly\.[0-9]{8}$'

# Published nightlies, newest first. The date ends the tag, so it is the sort key.
nightlies() {
    gh release list --limit 1000 --json tagName --jq '.[].tagName' | { grep -E "${nightly_tag}" || true; } |
        sed -E 's/^(.*\.)([0-9]{8})$/\2 \1\2/' | sort -r | cut -d' ' -f2
}
open_issue() {
    gh issue list --state open --limit 1000 --json number,title |
        jq -r --arg title "${issue_title}" '[.[] | select(.title == $title)][0].number // empty'
}

case "${1:-}" in
plan)
    version="$(sed -nE '/^project\(openRender/,/\)/s/^ *VERSION +([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' CMakeLists.txt)"
    [ -n "${version}" ] || { echo "nightly.sh: no project version in CMakeLists.txt" >&2; exit 1; }
    marker="nightly.$(date -u +%Y%m%d)"
    tag="v${version}-${marker}"
    build=true
    if [ "${DRY_RUN:-}" != true ]; then
        last="$(nightlies | head -1)"
        if [ "${last}" = "${tag}" ]; then
            echo "${tag} is already published"; build=false
        elif [ -n "${last}" ] && [ "$(gh api "repos/${GH_REPO}/commits/${last}" --jq .sha)" = "${SHA}" ]; then
            echo "master has not moved since ${last}"; build=false
        fi
    fi
    { echo "build=${build}"; echo "marker=${marker}"; echo "tag=${tag}"; } | tee -a "${GITHUB_OUTPUT}"
    ;;
publish)
    # GitHub turns "~" in an asset's name into ".", so rename first: SHA256SUMS must list the names people download.
    for file in packages/*~*; do
        [ ! -e "${file}" ] || mv -n "${file}" "${file//\~/.}"
    done
    (cd packages && sha256sum -- * > SHA256SUMS && cat SHA256SUMS)
    # 4 .deb, 4 Linux archives, 2 for macOS
    count="$(wc -l < packages/SHA256SUMS)"
    [ "${count}" -eq 10 ] || { echo "nightly.sh: expected 10 packages, got ${count}" >&2; exit 1; }
    {
        echo "Nightly build of \`master\` at ${SHA}. It passed the full test suite, but it is not a release."
        echo
        echo "Tests skipped because of open issues:"
        echo
        { grep -vE '^[[:space:]]*(#|$)' tests/ci/skips.txt || true; } |
            awk -F' *[|] *' '{ printf "- `%s` (%s): %s\n", $1, $2, $3 }'
    } > notes.md
    gh release create "${TAG}" packages/* --target "${SHA}" --prerelease --latest=false --title "${TAG#v}" --notes-file notes.md
    nightlies | tail -n +$((keep + 1)) | while read -r old; do
        echo "deleting ${old}"
        gh release delete "${old}" --cleanup-tag --yes
    done
    issue="$(open_issue)"
    [ -z "${issue}" ] || gh issue close "${issue}" --comment "${TAG} was published."
    ;;
report)
    text="The nightly of ${SHA} was not published: ${RESULTS}. Run: ${RUN_URL}"
    issue="$(open_issue)"
    if [ -n "${issue}" ]; then
        gh issue comment "${issue}" --body "${text}"
    else
        gh issue create --title "${issue_title}" --body "${text}"
    fi
    ;;
*) echo "usage: nightly.sh plan|publish|report" >&2; exit 2 ;;
esac
