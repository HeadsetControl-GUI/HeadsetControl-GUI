#!/usr/bin/env bash
set -euo pipefail

: "${GH_TOKEN:?Set the WINGET_DEPLOY_TOKEN secret}"
package_id=LeoKlaus.HeadsetControl-GUI
upstream=microsoft/winget-pkgs
fork_owner=HeadsetControl-GUI
fork="$fork_owner/winget-pkgs"

if [[ ! "$RELEASE_TAG" =~ ^[0-9A-Za-z][0-9A-Za-z._+-]*$ ]] ||
   ! git check-ref-format "refs/tags/$RELEASE_TAG"; then
    echo "::error::Invalid release tag: $RELEASE_TAG"
    exit 1
fi

release=$(GH_TOKEN="$RELEASE_TOKEN" gh release view "$RELEASE_TAG" --repo "$GITHUB_REPOSITORY" \
    --json tagName,isDraft,isPrerelease,assets,url)
if ! jq -e --arg tag "$RELEASE_TAG" '.tagName == $tag and (.isDraft or .isPrerelease | not)' <<< "$release" >/dev/null ||
   [[ "$RELEASE_TAG" == continuous ]]; then
    echo "::error::WinGet requires a published stable release."
    exit 1
fi
if ! installer_url=$(jq -er '.assets[] | select(.name == "HeadsetControl-GUI_windows_x64.zip") | .url' <<< "$release"); then
    echo "::error::The $RELEASE_TAG release is missing HeadsetControl-GUI_windows_x64.zip."
    exit 1
fi
release_url=$(jq -er '.url' <<< "$release")
version=${RELEASE_TAG#v}

export GITHUB_TOKEN="$GH_TOKEN"
export KOMAC_NO_UPDATE_NOTIFIER=1
versions=$(komac list-versions "$package_id" --json)
if jq -e --arg version "$version" 'index($version) != null' <<< "$versions" >/dev/null; then
    echo "$package_id $version is already in WinGet."
    exit 0
fi

work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
komac update "$package_id" --version "$version" --urls "$installer_url" \
    --release-notes-url "$release_url" --exit --output "$work"

manifest_dir="manifests/l/LeoKlaus/HeadsetControl-GUI/$version"
shopt -s nullglob
manifests=("$work/$manifest_dir/"*.yaml)
if (( ${#manifests[@]} == 0 )); then
    echo "Komac skipped generation because a WinGet PR already exists for $version."
    exit 0
fi
if (( ${#manifests[@]} < 3 )); then
    echo "::error::Komac generated an incomplete manifest set for $version."
    exit 1
fi

# Start from a commit already in both repositories. Only the manifests go into
# the PR, so the token does not have to update workflow files in the fork.
upstream_branch=$(gh api "repos/$upstream" --jq .default_branch)
fork_branch=$(gh api "repos/$fork" --jq .default_branch)
base_sha=$(gh api "repos/$upstream/compare/microsoft:$upstream_branch...$fork_owner:$fork_branch?per_page=1" \
    --jq .merge_base_commit.sha)
if [[ ! "$base_sha" =~ ^[0-9a-f]{40}$ ]]; then
    echo "::error::Could not identify a common commit in the WinGet fork."
    exit 1
fi
branch="headsetcontrol-gui/$version/$GITHUB_RUN_ID-$GITHUB_RUN_ATTEMPT"
gh api --method POST "repos/$fork/git/refs" -f ref="refs/heads/$branch" -f sha="$base_sha" >/dev/null

title="New version: $package_id version $version"
query='mutation($input: CreateCommitOnBranchInput!) { createCommitOnBranch(input: $input) { commit { url } } }'
for file in "${manifests[@]}"; do
    jq -n --arg path "$manifest_dir/${file##*/}" --rawfile contents "$file" \
        '{path: $path, contents: ($contents | @base64)}'
done | jq -s --arg query "$query" --arg repo "$fork" --arg branch "$branch" \
    --arg base "$base_sha" --arg title "$title" \
    '{query: $query, variables: {input: {
        branch: {repositoryNameWithOwner: $repo, branchName: $branch},
        expectedHeadOid: $base, message: {headline: $title}, fileChanges: {additions: .}
    }}}' | gh api graphql --input - --jq .data.createCommitOnBranch.commit.url

gh api --method POST "repos/$upstream/pulls" -f head="$fork_owner:$branch" -f base="$upstream_branch" \
    -f title="$title" -f body="WinGet manifests for $release_url." -F maintainer_can_modify=false --jq .html_url
