#!/usr/bin/env bash
# The steps of .github/workflows/publish-release.yml that check and talk to GitHub (docs/RELEASING.md).
#   release.sh plan     check the commit, the version and the tag; a publish run also checks its dry run
#   release.sh publish  publish ./packages as the release vX.Y.Z of the commit
# Set by the workflow: GH_TOKEN, GH_REPO, GITHUB_SHA, GITHUB_OUTPUT; INPUT_SHA, INPUT_VERSION, PUBLISH, REF and
# DRY_RUN_ID for plan; TAG for publish.
set -euo pipefail
# shellcheck source=scripts/ci/release-common.sh
. "$(dirname "$0")/release-common.sh"

final='^v[0-9]+\.[0-9]+\.[0-9]+$'

case "${1:-}" in
plan)
    # The run builds and tests the tip of the branch it was started on, so the commit asked for must be that tip. A
    # short id of at least 7 characters is accepted, as git takes one.
    sha="$(printf '%s' "${INPUT_SHA}" | tr '[:upper:]' '[:lower:]')"
    if ! [[ "${sha}" =~ ^[0-9a-f]{7,40}$ && "${GITHUB_SHA}" == "${sha}"* ]]; then
        echo "release.sh: ${REF} is at ${GITHUB_SHA}, not ${INPUT_SHA}" >&2
        exit 1
    fi
    version="$(project_version)"
    [ -n "${version}" ] || { echo "release.sh: no project version in CMakeLists.txt" >&2; exit 1; }
    marker="$(prerelease_marker)"
    tag="v${version}"
    problems=()
    [ "${INPUT_VERSION}" = "${version}" ] ||
        problems+=("the version asked for is ${INPUT_VERSION}, CMakeLists.txt has ${version}")
    [ -z "${marker}" ] || problems+=("CMakeLists.txt sets the prerelease marker ${marker}; a release has none")
    [ "${REF}" = "release/${version%.*}" ] || problems+=("${tag} is published from release/${version%.*}, not ${REF}")
    ! gh api "repos/${GH_REPO}/git/ref/tags/${tag}" > /dev/null 2>&1 || problems+=("the tag ${tag} exists")
    if [ "${PUBLISH}" = true ]; then
        [ -n "${DRY_RUN_ID}" ] || problems+=("a publish run needs the id of its dry run")
        if [ -n "${DRY_RUN_ID}" ]; then
            # The dry run must be this workflow's, of this commit, a dry run, and successful: its packages are the
            # ones published.
            run="$(gh api "repos/${GH_REPO}/actions/runs/${DRY_RUN_ID}" \
                --jq '[.path, .head_sha, .conclusion, .display_title] | @tsv')"
            IFS=$'\t' read -r path head conclusion title <<< "${run}"
            [ "${path}" = .github/workflows/publish-release.yml ] || problems+=("run ${DRY_RUN_ID} is ${path}")
            [ "${head}" = "${GITHUB_SHA}" ] || problems+=("run ${DRY_RUN_ID} tested ${head}")
            [ "${conclusion}" = success ] || problems+=("run ${DRY_RUN_ID} ended with ${conclusion:-no result}")
            [[ "${title}" == *"(dry run)"* ]] || problems+=("run ${DRY_RUN_ID} is not a dry run")
        fi
    fi
    if [ "${#problems[@]}" -gt 0 ]; then
        printf '%s\n' "${problems[@]/#/release.sh: }" >&2
        # A dry run reports them and goes on, so a rehearsal can run anywhere; a publish run stops.
        [ "${PUBLISH}" != true ] || exit 1
        echo "A publish run of this commit would refuse." >&2
    fi
    echo "tag=${tag}" | tee -a "${GITHUB_OUTPUT}"
    ;;
publish)
    checksum_packages
    {
        echo "openRender ${TAG#v}, built from \`${REF}\` at ${GITHUB_SHA}. It passed the full test suite of that commit."
        echo
        skipped_tests
    } > notes.md
    # The highest version is the latest release, so publishing an older line later does not take that place.
    highest="$({ gh release list --limit 1000 --exclude-pre-releases --json tagName --jq '.[].tagName'
        echo "${TAG}"; } | { grep -E "${final}" || true; } | sort -V | tail -1)"
    latest=false
    [ "${highest}" != "${TAG}" ] || latest=true
    gh release create "${TAG}" packages/* --target "${GITHUB_SHA}" --latest="${latest}" --title "${TAG#v}" \
        --notes-file notes.md
    ;;
*) echo "usage: release.sh plan|publish" >&2; exit 2 ;;
esac
