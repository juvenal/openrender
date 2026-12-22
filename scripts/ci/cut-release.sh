#!/usr/bin/env bash
# The steps of .github/workflows/cut-release.yml that check and talk to GitHub (docs/RELEASING.md).
#   cut-release.sh plan  check the commit and the version; prints the full commit id
#   cut-release.sh cut   create release/X.Y at the commit, open the pull request that empties the line's prerelease
#                        marker and the one that raises master's version, and start their gates. A cut that stopped
#                        halfway is finished by running it again: every step already done is skipped.
# Set by the workflow: GH_TOKEN, GH_REPO, GITHUB_SHA, GITHUB_OUTPUT; INPUT_SHA, INPUT_VERSION, DRY_RUN and REF for
# plan; SHA and VERSION for cut. The run is started on master and checks it out with its whole history.
set -euo pipefail
# shellcheck source=scripts/ci/release-common.sh
. "$(dirname "$0")/release-common.sh"

# The commits the workflow makes carry the maintainer's name and GitHub address, as the packages do.
author=(-c "user.name=Juvenal A. Silva Jr." -c "user.email=24898+juvenal@users.noreply.github.com")

# Whether the remote has the branch.
has_branch() { git ls-remote --exit-code -q origin "refs/heads/$1" > /dev/null; }

# open_pr BRANCH BASE GATE TITLE BODY: open the pull request of BRANCH unless it has one, and start the gate of an open
# one. A pull request opened by a workflow starts no workflow, so the gate is started here; it reports on the head.
open_pr() {
    local state
    state="$(gh pr list --head "$1" --base "$2" --state all --json state --jq '.[0].state // ""')"
    if [ -z "${state}" ]; then
        gh pr create --base "$2" --head "$1" --title "$4" --body "$5"
        state=OPEN
    fi
    [ "${state}" != OPEN ] || gh workflow run "$3" --ref "$1"
}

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
    # The line's first pull request gets its gate from the commit's own gate-release.yml, started by hand.
    git show "${sha}:.github/workflows/gate-release.yml" 2> /dev/null | grep -q '^ *workflow_dispatch:' ||
        { echo "cut-release.sh: ${sha}'s gate-release.yml can't be started by hand; cut its line by hand" >&2; exit 1; }
    git show "${sha}:CMakeLists.txt" > cut-CMakeLists.txt
    found="$(project_version cut-CMakeLists.txt)"
    rm -f cut-CMakeLists.txt
    problems=()
    [ "${REF}" = master ] || problems+=("the run must be started on master, not ${REF}")
    git merge-base --is-ancestor "${sha}" "${GITHUB_SHA}" || problems+=("${sha} is not on master")
    [ "${found}" = "${INPUT_VERSION}.0" ] ||
        problems+=("release/${INPUT_VERSION} starts at version ${INPUT_VERSION}.0; ${sha} has ${found:-none}")
    # An existing line at this very commit is a cut that stopped halfway; running it again finishes it.
    tip="$(gh api "repos/${GH_REPO}/git/ref/heads/release/${INPUT_VERSION}" --jq .object.sha 2> /dev/null || true)"
    [ -z "${tip}" ] || [ "${tip}" = "${sha}" ] || problems+=("release/${INPUT_VERSION} exists, at ${tip}")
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

    if gh api "repos/${GH_REPO}/git/ref/heads/${line}" > /dev/null 2>&1; then
        echo "${line} exists"
    else
        gh api -X POST "repos/${GH_REPO}/git/refs" -f "ref=refs/heads/${line}" -f "sha=${SHA}" > /dev/null
        echo "created ${line} at ${SHA}"
    fi

    # The line releases ${VERSION}.0 with no prerelease marker (release.sh refuses one).
    branch="cut/${VERSION}-release"
    if ! has_branch "${branch}"; then
        git switch -c "${branch}" "${SHA}"
        sed -i -E 's/^(set\(OPENRENDER_VERSION_PRERELEASE_DEFAULT )"[^"]*"\)/\1"")/' CMakeLists.txt
        [ -z "$(prerelease_marker)" ] || { echo "cut-release.sh: the marker is still set" >&2; exit 1; }
        git "${author[@]}" commit -q -am "release: drop the prerelease marker for ${VERSION}.0"
        git push -q origin "${branch}"
    fi
    open_pr "${branch}" "${line}" gate-release.yml "release: drop the prerelease marker for ${VERSION}.0" \
        "Makes ${line} releasable: \`orender -v\` prints ${VERSION}.0, as \`publish-release.yml\` requires."

    # Master moves on to the next minor version, from its tip now (the run may have taken hours).
    branch="cut/${VERSION}-bump"
    if ! has_branch "${branch}"; then
        git fetch -q origin master
        git switch -c "${branch}" origin/master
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
        git push -q origin "${branch}"
    fi
    open_pr "${branch}" master gate-master.yml "release: raise master to ${next}" \
        "${line} was cut at ${SHA}. Master carries the next minor version, ${next}, with the marker dev.1."
    ;;
*) echo "usage: cut-release.sh plan|cut" >&2; exit 2 ;;
esac
