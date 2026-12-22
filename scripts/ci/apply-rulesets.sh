#!/usr/bin/env bash
# Compare the repository rulesets in .github/rulesets/ with the ones live on GitHub, or apply them.
#   scripts/ci/apply-rulesets.sh --check   compare only; exits 1 if a ruleset is missing or differs, or a live one has no file
#   scripts/ci/apply-rulesets.sh --apply   create the missing rulesets and update the ones that differ
# A ruleset is matched by its name. Only the fields a file names are compared: GitHub adds fields of its own.
# Needs jq and gh signed in as a repository admin; GH_REPO overrides the repository (default: the current one).
set -euo pipefail

mode="${1:-}"
case "${mode}" in
    --check | --apply) ;;
    *) echo "usage: $0 --check | --apply" >&2; exit 2 ;;
esac

dir="$(cd "$(dirname "$0")/../../.github/rulesets" && pwd)"
repo="${GH_REPO:-$(gh repo view --json nameWithOwner --jq .nameWithOwner)}"

# The live value cut down to the fields the file names, rules in type order on both sides.
# shellcheck disable=SC2016  # $f and $l are jq variables
shape='
  def shape($f):
    . as $l
    | if ($f | type) == "object" and ($l | type) == "object" then
        reduce ($f | keys_unsorted[]) as $k ({}; .[$k] = ($l[$k] | shape($f[$k])))
      elif ($f | type) == "array" and ($l | type) == "array" and ($f | length) == ($l | length) then
        [range(0; $f | length) as $i | $l[$i] | shape($f[$i])]
      else $l end;
  def norm: if has("rules") then .rules |= sort_by(.type) else . end;
  ($file[0] | norm) as $f | norm | shape($f)'

tmp="$(mktemp -d)"
trap 'rm -rf "${tmp}"' EXIT

gh api "repos/${repo}/rulesets" --paginate --jq '.[] | "\(.id)\t\(.name)"' > "${tmp}/live.tsv"

status=0
for file in "${dir}"/*.json; do
    name="$(jq -r .name "${file}")"
    id="$(awk -F'\t' -v n="${name}" '$2 == n { print $1 }' "${tmp}/live.tsv")"
    if [ -z "${id}" ]; then
        echo "${name}: missing"
        if [ "${mode}" = --apply ]; then
            gh api --method POST "repos/${repo}/rulesets" --input "${file}" --jq '"  created, id \(.id)"'
        else
            status=1
        fi
        continue
    fi
    gh api "repos/${repo}/rulesets/${id}" > "${tmp}/live.json"
    jq -S --slurpfile file "${file}" "${shape}" "${tmp}/live.json" > "${tmp}/have.json"
    jq -S 'if has("rules") then .rules |= sort_by(.type) else . end' "${file}" > "${tmp}/want.json"
    if diff -u --label "live ${name}" --label "${file#"${dir}/"}" "${tmp}/have.json" "${tmp}/want.json"; then
        echo "${name}: matches (id ${id})"
    elif [ "${mode}" = --apply ]; then
        gh api --method PUT "repos/${repo}/rulesets/${id}" --input "${file}" --jq '"  updated, id \(.id)"'
    else
        status=1
    fi
done

# A live ruleset no file names: reported, never deleted (delete it by hand once its removal has merged)
jq -r .name "${dir}"/*.json > "${tmp}/names.txt"
while IFS=$'\t' read -r id name; do
    if ! grep -qxF "${name}" "${tmp}/names.txt"; then
        echo "${name}: live (id ${id}) but no file in .github/rulesets"
        status=1
    fi
done < "${tmp}/live.tsv"
exit "${status}"
