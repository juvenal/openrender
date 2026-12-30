#!/usr/bin/env bash
# The steps of .github/workflows/patch-release.yml (docs/RELEASING.md, "Patch versions").
#   patch-release.sh selftest  check the decision table below against fixed cases; talks to nothing
#   patch-release.sh run       look at the tip of the newest release line and take the next step of its patch release:
#                              start a dry run of publish-release.yml, publish a successful one, wait, or report
# Set by the workflow: GH_TOKEN, GH_REPO, RUN_URL.
#
# The job never chooses what is released: a release line's patch version is raised by the pull request that ports a fix,
# and the tip of the line is what the dry run tests. The job only does what the maintainer would do by hand, under two
# rules that no input can change:
#   - it publishes from release/1.5 on (publish_floor); on an older line it rehearses: it starts the dry run and stops;
#   - it publishes X.Y.N with N >= 1 only; X.Y.0, a line's first version, is always published by hand.
set -euo pipefail
# shellcheck source=scripts/ci/release-common.sh
. "$(dirname "$0")/release-common.sh"

publish_floor=(1 5) # the first (major, minor) the job publishes
dry_run_days=6      # a dry run's packages are kept 7 days; an older one is not used
cancel_hours=12     # a cancelled run older than this is treated as no run: rerun-unstarted.yml has given up on it
# The jobs whose failure counts: every job but the summary jobs, which fail whenever another job was cancelled
# (rerun-unstarted.yml leaves them out the same way). Applied to a run's jobs listing.
failed_jobs='[.jobs[] | select(.conclusion == "failure" and (.steps | length) > 0)
    | select(.name | test("(^|/ )(result|master-gate|release-gate)$") | not)] | length'
issue_title="Patch release failed"

# The newest release line among the branch names on stdin (release/X.Y only), or nothing.
newest_line() {
    { grep -E '^release/[0-9]+\.[0-9]+$' || true; } | sort -V | tail -1
}

# Whether the version X.Y.Z is at or above publish_floor.
at_or_above_floor() {
    local major minor
    IFS=. read -r major minor _ <<< "$1"
    [ "${major}" -gt "${publish_floor[0]}" ] || { [ "${major}" -eq "${publish_floor[0]}" ] && [ "${minor}" -ge "${publish_floor[1]}" ]; }
}

# decide LINE VERSION MARKER TAG CHANGELOG DRY PUB: the next step, as "<step> <reason>".
#   LINE     X.Y of the branch;  VERSION  X.Y.Z of its CMakeLists.txt;  MARKER  its prerelease marker
#   TAG      exists | absent (the tag vVERSION)
#   CHANGELOG  yes | no: the tip's ChangeLog.md has a section "## [VERSION]"
#   DRY      the newest dry run of the tip for VERSION: none | running | success | stale | failed | cancelled
#   PUB      the newest publish run of the tip for VERSION: none | running | failed | cancelled
# Steps: stop, wait, dry-run (start one), rehearse (a publish the job does not make), publish, report.
decide() {
    local line="$1" version="$2" marker="$3" tag="$4" changelog="$5" dry="$6" pub="$7"
    [[ "${version}" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "stop no version in CMakeLists.txt"; return; }
    [ "${version%.*}" = "${line}" ] || { echo "stop release/${line} carries version ${version}"; return; }
    [ -z "${marker}" ] || { echo "stop the prerelease marker is ${marker}"; return; }
    [ "${tag}" != exists ] || { echo "stop v${version} is published"; return; }
    [ "${version##*.}" -ge 1 ] || { echo "stop ${version} is a line's first version, published by hand"; return; }
    # Nothing is tested or published before the line's ChangeLog.md has the version's section: the documentation
    # session's pull request that adds it moves the tip, which would throw away a dry run started before it.
    [ "${changelog}" = yes ] ||
        { echo "wait ChangeLog.md on release/${line} has no section for ${version}; waiting for the documentation session's PR"; return; }
    case "${pub}" in
    running) echo "wait the publish run of ${version} is under way"; return ;;
    failed) echo "report the publish run of ${version} failed"; return ;;
    cancelled) echo "wait the publish run of ${version} was cancelled less than ${cancel_hours} hours ago"; return ;;
    esac
    case "${dry}" in
    none) echo "dry-run no dry run of the tip for ${version}" ;;
    running) echo "wait the dry run of ${version} is under way" ;;
    failed) echo "report the dry run of ${version} failed" ;;
    cancelled) echo "wait the dry run of ${version} was cancelled less than ${cancel_hours} hours ago" ;;
    stale)
        if at_or_above_floor "${version}"; then echo "dry-run the dry run of ${version} is older than ${dry_run_days} days"
        else echo "rehearse the dry run of ${version} is older than ${dry_run_days} days; a publish by hand needs a new one"; fi ;;
    success)
        if at_or_above_floor "${version}"; then echo "publish the dry run of ${version} passed"
        else echo "rehearse the dry run of ${version} passed; release/${line} is published by hand"; fi ;;
    *) echo "stop unknown dry run state ${dry}" ;;
    esac
}

selftest() {
    local fails=0 got want
    check() { # want, then the arguments of decide
        want="$1"; shift
        got="$(decide "$@")"; got="${got%% *}"
        [ "${got}" = "${want}" ] || { echo "decide $* gave ${got}, not ${want}" >&2; fails=$((fails + 1)); }
    }
    check rehearse 1.4 1.4.16 "" absent yes success none
    check dry-run  1.4 1.4.16 "" absent yes none none
    check rehearse 1.4 1.4.16 "" absent yes stale none
    check stop     1.5 1.5.0  "" absent yes success none
    check publish  1.5 1.5.1  "" absent yes success none
    check publish  2.0 2.0.1  "" absent yes success none
    check publish  1.10 1.10.3 "" absent yes success none
    check dry-run  1.5 1.5.1  "" absent yes stale none
    check stop     1.5 1.5.1  dev.0.1 absent yes success none
    check stop     1.5 1.5.1  "" exists yes success none
    check stop     1.5 1.6.1  "" absent yes success none
    check stop     1.5 ""     "" absent yes success none
    check wait     1.5 1.5.1  "" absent yes running none
    check wait     1.5 1.5.1  "" absent yes cancelled none
    check report   1.5 1.5.1  "" absent yes failed none
    check wait     1.5 1.5.1  "" absent yes success running
    check report   1.5 1.5.1  "" absent yes success failed
    check wait     1.5 1.5.1  "" absent yes success cancelled
    check stop     1.4 1.4.0  "" absent yes none none
    check wait     1.5 1.5.1  "" absent no none none
    check wait     1.4 1.4.16 "" absent no success none
    check stop     1.5 1.5.1  "" exists no none none
    got="$(jq -r "${failed_jobs}" <<< '{"jobs": [
        {"name": "suite / result", "conclusion": "failure", "steps": [1]},
        {"name": "release-gate", "conclusion": "failure", "steps": [1]},
        {"name": "suite / macos", "conclusion": "cancelled", "steps": []},
        {"name": "suite / linux", "conclusion": "failure", "steps": []}]}')"
    [ "${got}" = 0 ] || { echo "failed_jobs counted ${got} for a capacity cancel" >&2; fails=$((fails + 1)); }
    got="$(jq -r "${failed_jobs}" <<< '{"jobs": [
        {"name": "suite / result", "conclusion": "failure", "steps": [1]},
        {"name": "suite / linux", "conclusion": "failure", "steps": [1]}]}')"
    [ "${got}" = 1 ] || { echo "failed_jobs counted ${got} for a failed suite" >&2; fails=$((fails + 1)); }
    got="$(printf '%s\n' release/1.9 release/1.10 release/1.4 release/1.4-docs master | newest_line)"
    [ "${got}" = release/1.10 ] || { echo "newest_line gave ${got}, not release/1.10" >&2; fails=$((fails + 1)); }
    got="$(printf '%s\n' master | newest_line)"
    [ -z "${got}" ] || { echo "newest_line gave ${got} for no line" >&2; fails=$((fails + 1)); }
    [ "${fails}" -eq 0 ] || { echo "patch-release.sh: ${fails} selftest case(s) failed" >&2; exit 1; }
    echo "patch-release.sh: selftest passed"
}

# run_state KIND SHA VERSION LINE: the state of the newest publish-release.yml run of KIND ("dry run" or "publish")
# of SHA for VERSION on release/LINE, and its id: "<state> <id>". A job that failed after it started makes the run
# failed; a run that failed with no job started (no runner took it) is cancelled, which rerun-unstarted.yml retries.
run_state() {
    local kind="$1" sha="$2" version="$3" line="$4" run id status conclusion created updated failed age
    run="$(gh api "repos/${GH_REPO}/actions/workflows/publish-release.yml/runs?branch=release/${line}&head_sha=${sha}&per_page=100" \
        | jq -r --arg title "Release ${version} (${kind}) of " \
        '[.workflow_runs[] | select(.display_title | startswith($title))] | sort_by(.created_at) | last
         | if . == null then "" else [.id, .status, (.conclusion // ""), .created_at, .updated_at] | @tsv end')"
    [ -n "${run}" ] || { echo "none"; return; }
    IFS=$'\t' read -r id status conclusion created updated <<< "${run}"
    if [ "${status}" != completed ]; then echo "running ${id}"; return; fi
    case "${conclusion}" in
    success)
        age=$(( ($(date -u +%s) - $(date -u -d "${created}" +%s)) / 86400 ))
        if [ "${age}" -ge "${dry_run_days}" ]; then echo "stale ${id}"; else echo "success ${id}"; fi ;;
    failure)
        failed="$(gh api "repos/${GH_REPO}/actions/runs/${id}/jobs?per_page=100" | jq -r "${failed_jobs}")"
        if [ "${failed}" -gt 0 ]; then echo "failed ${id}"; else cancelled "${id}" "${updated}"; fi ;;
    *) cancelled "${id}" "${updated}" ;;
    esac
}

# cancelled ID UPDATED: a cancelled run, or no run once its last attempt ended more than cancel_hours ago.
cancelled() {
    local hours=$(( ($(date -u +%s) - $(date -u -d "$2" +%s)) / 3600 ))
    if [ "${hours}" -ge "${cancel_hours}" ]; then echo "none"; else echo "cancelled $1"; fi
}

open_issue() {
    gh issue list --state open --limit 1000 --json number,title |
        jq -r --arg title "${issue_title}" '[.[] | select(.title == $title)][0].number // empty'
}

# report TEXT RUN_ID: open the issue, or comment on it, once per failed run.
report() {
    local issue
    issue="$(open_issue)"
    if [ -z "${issue}" ]; then
        gh issue create --title "${issue_title}" --body "$1"
    elif ! grep -qF "runs/$2" <<< "$(gh issue view "${issue}" --json body,comments --jq '[.body, .comments[].body] | join("\n")')"; then
        gh issue comment "${issue}" --body "$1"
    else
        echo "issue #${issue} already names run $2"
    fi
}

run() {
    local branch line sha version marker tag=absent changelog dry dry_id pub pub_id step reason issue url
    branch="$(gh api "repos/${GH_REPO}/branches?per_page=100" --paginate --jq '.[].name' | newest_line)"
    [ -n "${branch}" ] || { echo "no release line"; return; }
    line="${branch#release/}"
    sha="$(gh api "repos/${GH_REPO}/commits/${branch}" --jq .sha)"
    gh api -H "Accept: application/vnd.github.raw" "repos/${GH_REPO}/contents/CMakeLists.txt?ref=${sha}" > line-CMakeLists.txt
    version="$(project_version line-CMakeLists.txt)"
    marker="$(prerelease_marker line-CMakeLists.txt)"
    rm -f line-CMakeLists.txt
    ! gh api "repos/${GH_REPO}/git/ref/tags/v${version}" > /dev/null 2>&1 || tag=exists
    changelog=no
    gh api -H "Accept: application/vnd.github.raw" "repos/${GH_REPO}/contents/ChangeLog.md?ref=${sha}" > line-ChangeLog.md
    ! grep -qE "^## \[${version//./\\.}\]" line-ChangeLog.md || changelog=yes
    rm -f line-ChangeLog.md
    read -r dry dry_id <<< "$(run_state "dry run" "${sha}" "${version}" "${line}")"
    read -r pub pub_id <<< "$(run_state publish "${sha}" "${version}" "${line}")"
    [ "${pub}" != success ] && [ "${pub}" != stale ] || pub=none # a finished publish made the tag, checked above
    read -r step reason <<< "$(decide "${line}" "${version}" "${marker}" "${tag}" "${changelog}" "${dry}" "${pub}")"
    echo "${branch} at ${sha}, version ${version:-none}: ${step}, ${reason}"
    url="https://github.com/${GH_REPO}/actions/runs"
    case "${step}" in
    stop)
        issue="$(open_issue)"
        if [ "${tag}" = exists ] && [ -n "${issue}" ]; then gh issue close "${issue}" --comment "v${version} was published."; fi ;;
    wait | rehearse) ;;
    dry-run)
        gh workflow run publish-release.yml --ref "${branch}" -f sha="${sha}" -f version="${version}" ;;
    publish)
        gh workflow run publish-release.yml --ref "${branch}" -f sha="${sha}" -f version="${version}" \
            -f publish=true -f dry-run-id="${dry_id}" ;;
    report)
        if [ "${pub}" = failed ]; then
            report "The publish run of v${version} from ${branch} at ${sha} failed: ${url}/${pub_id}. Patch release job: ${RUN_URL}" "${pub_id}"
        else
            report "The dry run of v${version} from ${branch} at ${sha} failed: ${url}/${dry_id}. Nothing is published until the line moves. Patch release job: ${RUN_URL}" "${dry_id}"
        fi ;;
    esac
}

case "${1:-}" in
selftest) selftest ;;
run) run ;;
*) echo "usage: patch-release.sh selftest|run" >&2; exit 2 ;;
esac
