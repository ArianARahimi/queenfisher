#!/bin/sh
# Signs and publishes the release CI drafts for a "Release vX.Y.Z" commit. Run it right
# after pushing that commit: it waits for CI, checks every file, asks for the key's
# passphrase only once everything checks out, then offers to publish.
#   tools/sign-release.sh
# Needs gh (logged in), git, openssl, xxd and the key from make-release-key.sh.
set -eu
repo=ArianARahimi/queenfisher
key=${QF_RELEASE_KEY:-$HOME/.config/queenfisher-release/release-key.pem}
root=$(cd "$(dirname "$0")/.." && pwd)
[ -r "$key" ] || { echo "No release key at $key (tools/make-release-key.sh makes one)."; exit 1; }

# The release is whatever main ends with on GitHub, and it must say so.
git -C "$root" fetch -q origin main
commit=$(git -C "$root" rev-parse origin/main)
version=$(git -C "$root" show "$commit:CMakeLists.txt" | sed -n 's/^project(Queenfisher VERSION \([0-9.]*\).*/\1/p')
tag="v$version"
subject=$(git -C "$root" log -1 --format=%s "$commit")
[ "$subject" = "Release $tag" ] || { echo "origin/main is '$subject', not 'Release $tag'."; exit 1; }

echo "Waiting for CI to draft $tag (from ${commit%"${commit#????????}"})..."
waited=0
until [ "$(gh release view "$tag" -R "$repo" --json isDraft --jq .isDraft 2>/dev/null)" = true ]; do
    conclusion=$(gh run list -R "$repo" --commit "$commit" --workflow build.yml --json conclusion --jq '.[0].conclusion' 2>/dev/null || true)
    case $conclusion in
        failure|cancelled|timed_out) echo "CI ended with '$conclusion': https://github.com/$repo/actions"; exit 1 ;;
        success) [ "$(gh release view "$tag" -R "$repo" --json isDraft --jq .isDraft 2>/dev/null)" = true ] && break
                 echo "CI finished but made no draft $tag (already published?)."; exit 1 ;;
    esac
    [ "$waited" -lt 7200 ] || { echo "No draft after two hours."; exit 1; }
    sleep 60
    waited=$((waited + 60))
done
target=$(gh release view "$tag" -R "$repo" --json targetCommitish --jq .targetCommitish)
[ "$target" = "$commit" ] || { echo "The draft was made from $target, not $commit."; exit 1; }

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
gh release download "$tag" -R "$repo" -D "$work"
cd "$work"
rm -f SHA256SUMS.sig
grep -v '^# signed ' SHA256SUMS > SHA256SUMS.tmp || true   # a draft signed before gets a new date
mv SHA256SUMS.tmp SHA256SUMS

# Sign only what was checked: every file matches, nothing is unlisted, and each one was
# built by this repository's workflow at exactly this commit on GitHub's own runners.
sha256sum --strict -c --quiet SHA256SUMS
listed=$(awk '{print $2}' SHA256SUMS | sort)
# shellcheck disable=SC2010  # release file names have no spaces or newlines
present=$(ls | grep -vx SHA256SUMS | sort)
[ "$listed" = "$present" ] || { echo "SHA256SUMS doesn't list exactly the files in the release."; exit 1; }
for file in $present; do
    gh attestation verify "$file" -R "$repo" --signer-workflow "$repo/.github/workflows/build.yml" \
        --source-digest "$commit" --deny-self-hosted-runners >/dev/null ||
        { echo "$file: no attestation from this commit's CI run. Not signing."; exit 1; }
    echo "  built by CI at this commit: $file"
done

# Signed last, so the passphrase prompt comes only after every check (VirusTotal ran in CI).
echo "# signed $(date -u +%Y-%m-%dT%H:%M:%SZ)" >> SHA256SUMS
echo "Signing $tag (asks for the key's passphrase):"
openssl pkeyutl -sign -rawin -inkey "$key" -in SHA256SUMS -out SHA256SUMS.sig

# This release's own code must accept the signature, or it couldn't hear of the next one.
accepted=no
for hex in $(git -C "$root" show "$commit:src/core/AppUpdate.h" | sed -n '/releaseKeys = {/,/};/s/.*"\([0-9a-f]\{64\}\)".*/\1/p'); do
    printf '302a300506032b6570032100%s' "$hex" | xxd -r -p > key.der
    if openssl pkeyutl -verify -rawin -pubin -keyform DER -inkey key.der -in SHA256SUMS -sigfile SHA256SUMS.sig >/dev/null 2>&1; then
        accepted=yes
    fi
done
rm -f key.der
[ "$accepted" = yes ] || { echo "No key in this release's releaseKeys accepts the signature. Nothing uploaded."; exit 1; }
echo "The signature checks out with the release's own releaseKeys."

gh release upload "$tag" SHA256SUMS SHA256SUMS.sig --clobber -R "$repo"
printf 'Publish %s now? Installed copies hear of it within a day. [y/N] ' "$tag"
read -r answer
if [ "$answer" = y ]; then
    gh release edit "$tag" -R "$repo" --draft=false --latest
    echo "Published: https://github.com/$repo/releases/tag/$tag"
else
    echo "Left as a signed draft. Run this again or publish it on GitHub when ready."
fi
