#!/usr/bin/env bash
# The steps of .github/workflows/cut-release.yml that check and talk to GitHub (docs/RELEASING.md).
#   cut-release.sh plan  check the commit and the version; prints the full commit id
#   cut-release.sh cut   create release/X.Y at the commit, open the pull request that empties the line's prerelease
#                        marker and the one that raises master's version, and start their gates
# Set by the workflow: GH_TOKEN, GH_REPO, GITHUB_SHA, GITHUB_OUTPUT; INPUT_SHA, INPUT_VERSION, DRY_RUN and REF for
# plan; SHA and VERSION for cut. The run is started on master and checks it out with its whole history.
set -euo pipefail
# shellcheck source=scripts/ci/release-common.sh
. "$(dirname "$0")/release-common.sh"

# The commits the workflow makes carry the maintainer's name and GitHub address, as the packages do.
author=(-c "user.name=Juvenal A. Silva Jr." -c "user.email=24898+juvenal@users.noreply.github.com")

case "${1:-}" in
plan)
    [[ "${INPUT_VERSION}" =~ ^[0-9]+\.[0-9]+$ ]] ||
        { echo "cut-release.sh: the version is X.Y, not ${INPUT_VERSION}" >&2; exit 1; }
    sha="$(git rev-parse --verify --quiet "${INPUT_SHA}^{commit}")" ||
        { echo "cut-release.sh: no commit ${INPUT_SHA}" >&2; exit 1; }
    # The suite runs the commit's own CI, so a commit from before it existed can't be tested here (docs/RELEASING.md:
    # such lines are made by hand).
    git cat-file -e "${sha}:.github/workflows/test-suite.yml" 2> /dev/null ||
        { echo "cut-release.sh: ${sha} has no CI; cut its line by hand" >&2; exit 1; }
    git show "${sha}:CMakeLists.txt" > cut-CMakeLists.txt
    found="$(project_version cut-CMakeLists.txt)"
    rm -f cut-CMakeLists.txt
    problems=()
    [ "${REF}" = master ] || problems+=("the run must be started on master, not ${REF}")
    git merge-base --is-ancestor "${sha}" "${GITHUB_SHA}" || problems+=("${sha} is not on master")
    [ "${found}" = "${INPUT_VERSION}.0" ] ||
        problems+=("release/${INPUT_VERSION} starts at version ${INPUT_VERSION}.0; ${sha} has ${found:-none}")
    ! gh api "repos/${GH_REPO}/git/ref/heads/release/${INPUT_VERSION}" > /dev/null 2>&1 ||
        problems+=("release/${INPUT_VERSION} exists")
    if [ "${#problems[@]}" -gt 0 ]; then
        printf '%s\n' "${problems[@]/#/cut-release.sh: }" >&2
        # A dry run reports them and goes on, so a rehearsal can test any commit of master; a cut stops.
        [ "${DRY_RUN}" = true ] || exit 1
        echo "A cut of this commit would refuse." >&2
    fi
    echo "sha=${sha}" | tee -a "${GITHUB_OUTPUT}"
    ;;
cut)
    line="release/${VERSION}"
    major="${VERSION%.*}"
    next="${major}.$((${VERSION#*.} + 1)).0"

    gh api -X POST "repos/${GH_REPO}/git/refs" -f "ref=refs/heads/${line}" -f "sha=${SHA}" > /dev/null
    echo "created ${line} at ${SHA}"

    # The line releases ${VERSION}.0 with no prerelease marker (release.sh refuses one).
    git switch -c "cut/${VERSION}-release" "${SHA}"
    sed -i -E 's/^(set\(OPENRENDER_VERSION_PRERELEASE_DEFAULT )"[^"]*"\)/\1"")/' CMakeLists.txt
    [ -z "$(prerelease_marker)" ] || { echo "cut-release.sh: the marker is still set" >&2; exit 1; }
    git "${author[@]}" commit -q -am "release: drop the prerelease marker for ${VERSION}.0"
    git push -q origin "cut/${VERSION}-release"
    gh pr create --base "${line}" --head "cut/${VERSION}-release" \
        --title "release: drop the prerelease marker for ${VERSION}.0" \
        --body "Makes ${line} releasable: \`orender -v\` prints ${VERSION}.0, as \`publish-release.yml\` requires."
    # A pull request opened by a workflow starts no workflow, so its gate is started here; it reports on the PR's head.
    gh workflow run gate-release.yml --ref "cut/${VERSION}-release"

    # Master moves on to the next minor version, from its tip now (the run may have taken hours).
    git fetch -q origin master
    git switch -c "cut/${VERSION}-bump" origin/master
    current="$(project_version)"
    if [ "${current}" != "${VERSION}.0" ]; then
        echo "cut-release.sh: master is at ${current}, not ${VERSION}.0, so its version is left alone" >&2
        exit 0
    fi
    sed -i -E "/^project\(openRender/,/\)/s/^( *VERSION +)${VERSION//./\\.}\.0/\1${next}/" CMakeLists.txt
    sed -i -E 's/^(set\(OPENRENDER_VERSION_PRERELEASE_DEFAULT )"[^"]*"\)/\1"dev.1")/' CMakeLists.txt
    [ "$(project_version)" = "${next}" ] && [ "$(prerelease_marker)" = dev.1 ] ||
        { echo "cut-release.sh: could not raise the version" >&2; exit 1; }
    git "${author[@]}" commit -q -am "release: raise master to ${next} after cutting ${line}"
    git push -q origin "cut/${VERSION}-bump"
    gh pr create --base master --head "cut/${VERSION}-bump" \
        --title "release: raise master to ${next}" \
        --body "${line} was cut at ${SHA}. Master carries the next minor version, ${next}, with the marker dev.1."
    gh workflow run gate-master.yml --ref "cut/${VERSION}-bump"
    ;;
*) echo "usage: cut-release.sh plan|cut" >&2; exit 2 ;;
esac
