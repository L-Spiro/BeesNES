#!/bin/bash
# Uploads the package made by make-mac-release.sh to a GitHub release as a draft, using the GitHub CLI (https://cli.github.com).
#
#	bash Tools/macOS/publish-github-release.sh [--publish]
#
# The tag is v<version> (MARKETING_VERSION in the Xcode project).  If the release does not exist yet, it is created as a draft
#	from the current commit with the notes in ReleaseNotes-macOS.md; if it exists (for example, made for the Windows build), the
#	macOS package is added to it.  Review the draft on GitHub and publish it there, or pass --publish to publish it now.
#
# Requires:  gh (brew install gh), signed in with "gh auth login".

set -euo pipefail

sScriptDir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
sRoot="$(cd "$sScriptDir/../.." && pwd)"
sOutDir="$sRoot/Build/macOS"
bPublish=0
[ "${1:-}" = "--publish" ] && bPublish=1

fail() { echo "error: $*" >&2; exit 1; }
command -v gh >/dev/null || fail "The GitHub CLI (gh) is not installed:  brew install gh"
gh auth status >/dev/null 2>&1 || fail "Sign in first:  gh auth login"

sVersion="$(xcodebuild -project "$sRoot/BeesNES.xcodeproj" -scheme "BeesNES macOS" -configuration Release -showBuildSettings 2>/dev/null \
	| awk -F' = ' '/^[[:space:]]*MARKETING_VERSION = /{ print $2; exit }')"
[ -n "$sVersion" ] || fail "Could not read MARKETING_VERSION."
sTag="v$sVersion"
sZip="$sOutDir/BeesNES-$sTag-macOS-Universal.zip"
[ -f "$sZip" ] || fail "$sZip was not found.  Run make-mac-release.sh first."

cd "$sRoot"
if gh release view "$sTag" >/dev/null 2>&1; then
	echo "Adding the macOS package to the existing release $sTag."
	gh release upload "$sTag" "$sZip" "$sZip.sha256" --clobber
else
	echo "Creating the draft release $sTag."
	sNotes="$(mktemp)"
	sed "s/__VERSION__/$sTag/g" "$sScriptDir/ReleaseNotes-macOS.md" > "$sNotes"
	gh release create "$sTag" "$sZip" "$sZip.sha256" --draft --title "BeesNES $sTag" --notes-file "$sNotes" --target "$(git rev-parse HEAD)"
	rm -f "$sNotes"
fi

if [ "$bPublish" -eq 1 ]; then
	gh release edit "$sTag" --draft=false
	echo "Published $sTag."
else
	echo "The release is a draft.  Review and publish it on GitHub:"
	gh release view "$sTag" --json url --jq .url
fi
