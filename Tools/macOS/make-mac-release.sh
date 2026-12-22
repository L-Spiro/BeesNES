#!/bin/bash
# Builds the macOS release of BeesNES and packages it for a GitHub release.
#
#	bash Tools/macOS/make-mac-release.sh [--with-moltenvk] [--output FOLDER]
#
# Produces, in Build/macOS/ (or FOLDER):
#	BeesNES-v<version>-macOS-Universal.zip			The file to attach to the GitHub release.
#	BeesNES-v<version>-macOS-Universal.zip.sha256	Its SHA-256 checksum.
#
# The version is MARKETING_VERSION in the Xcode project (target "BeesNES macOS", General > Identity > Version).
#
# The app is ad-hoc signed ("Sign to Run Locally"); no Apple Developer account is needed.  It is not notarized, so users must allow it
#	once in System Settings > Privacy & Security (see "Read Me First.txt").
#
# --with-moltenvk	Also bundles libMoltenVK.dylib from the Vulkan SDK into BeesNES.app/Contents/Frameworks so that the GPU (Vulkan) filters
#					work for users who have not installed the Vulkan SDK.  Without it, those filters fall back to their CPU versions.  The
#					dylib is taken from $MOLTENVK_DYLIB, or else from $VULKAN_SDK or the newest ~/VulkanSDK.  Its license (Apache 2.0) is
#					taken from $MOLTENVK_LICENSE, or else searched for in the SDK; the build stops if it cannot be found.

set -euo pipefail

sScriptDir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
sRoot="$(cd "$sScriptDir/../.." && pwd)"
sProject="$sRoot/BeesNES.xcodeproj"
sScheme="BeesNES macOS"
sOutDir="$sRoot/Build/macOS"
bMoltenVk=0

while [ $# -gt 0 ]; do
	case "$1" in
		--with-moltenvk) bMoltenVk=1; shift ;;
		--output) sOutDir="$2"; shift 2 ;;
		-h|--help) sed -n '2,20p' "$0"; exit 0 ;;
		*) echo "Unknown option: $1" >&2; exit 2 ;;
	esac
done

fail() { echo "error: $*" >&2; exit 1; }
step() { echo; echo "==> $*"; }

[ "$(uname -s)" = "Darwin" ] || fail "This script must be run on macOS."
command -v xcodebuild >/dev/null || fail "xcodebuild was not found.  Install Xcode and run: sudo xcode-select -s /Applications/Xcode.app"

step "Reading the version from the Xcode project"
sVersion="$(xcodebuild -project "$sProject" -scheme "$sScheme" -configuration Release -showBuildSettings 2>/dev/null \
	| awk -F' = ' '/^[[:space:]]*MARKETING_VERSION = /{ print $2; exit }')"
[ -n "$sVersion" ] || fail "Could not read MARKETING_VERSION."
sName="BeesNES-v${sVersion}-macOS-Universal"
echo "Version $sVersion -> $sName.zip"

sWork="$sOutDir/work"
sArchive="$sWork/BeesNES.xcarchive"
sStage="$sWork/$sName"
sZip="$sOutDir/$sName.zip"
rm -rf "$sWork" "$sZip" "$sZip.sha256"
mkdir -p "$sWork"

step "Archiving (Release, arm64 + x86_64)"
sLog="$sWork/xcodebuild.log"
echo "(full log: $sLog)"
if ! xcodebuild -project "$sProject" -scheme "$sScheme" -configuration Release \
	-destination "generic/platform=macOS" -archivePath "$sArchive" \
	ARCHS="arm64 x86_64" ONLY_ACTIVE_ARCH=NO \
	CODE_SIGN_IDENTITY="-" CODE_SIGN_STYLE=Manual DEVELOPMENT_TEAM="" \
	archive > "$sLog" 2>&1; then
	grep -E "error:" "$sLog" | head -n 40 >&2 || tail -n 40 "$sLog" >&2
	fail "The archive failed."
fi
[ -d "$sArchive/Products/Applications/BeesNES.app" ] || fail "The archive did not produce BeesNES.app (see $sLog)."

mkdir -p "$sStage"
ditto "$sArchive/Products/Applications/BeesNES.app" "$sStage/BeesNES.app"
sApp="$sStage/BeesNES.app"
sRes="$sApp/Contents/Resources"

if [ "$bMoltenVk" -eq 1 ]; then
	step "Bundling MoltenVK"
	sDylib="${MOLTENVK_DYLIB:-}"
	if [ -z "$sDylib" ]; then
		for sCand in "${VULKAN_SDK:-}/lib/libMoltenVK.dylib" $(ls -d "$HOME"/VulkanSDK/*/macOS/lib/libMoltenVK.dylib 2>/dev/null | sort -r); do
			if [ -f "$sCand" ]; then sDylib="$sCand"; break; fi
		done
	fi
	[ -n "$sDylib" ] && [ -f "$sDylib" ] || fail "libMoltenVK.dylib was not found.  Set MOLTENVK_DYLIB=/path/to/libMoltenVK.dylib."
	sArchs="$(lipo -archs "$sDylib")"
	case " $sArchs " in *" arm64 "*) ;; *) fail "$sDylib has no arm64 code ($sArchs)." ;; esac
	case " $sArchs " in *" x86_64 "*) ;; *) fail "$sDylib has no x86_64 code ($sArchs)." ;; esac

	sLicense="${MOLTENVK_LICENSE:-}"
	if [ -z "$sLicense" ]; then
		sSdkRoot="$(cd "$(dirname "$sDylib")/../.." && pwd)"
		sLicense="$(find "$sSdkRoot" -maxdepth 6 \( -iname "LICENSE*" -o -iname "COPYING*" \) -ipath "*moltenvk*" -type f 2>/dev/null | head -n 1 || true)"
	fi
	[ -n "$sLicense" ] && [ -f "$sLicense" ] || fail "MoltenVK's license was not found.  Set MOLTENVK_LICENSE=/path/to/MoltenVK/LICENSE."

	mkdir -p "$sApp/Contents/Frameworks"
	cp -f "$sDylib" "$sApp/Contents/Frameworks/libMoltenVK.dylib"
	cp -f "$sLicense" "$sRes/Licenses/MoltenVK license.txt"
	echo "Bundled $sDylib ($sArchs)"
fi

step "Signing (ad-hoc)"
codesign --force --deep --sign - --timestamp=none "$sApp"

step "Checking the app"
sExe="$sApp/Contents/MacOS/BeesNES"
sArchs="$(lipo -archs "$sExe")"
echo "Architectures: $sArchs"
case " $sArchs " in *" arm64 "*) ;; *) fail "BeesNES has no arm64 code." ;; esac
case " $sArchs " in *" x86_64 "*) ;; *) fail "BeesNES has no x86_64 code." ;; esac

codesign --verify --deep --strict "$sApp" || fail "The signature does not verify."
codesign -dv "$sApp" 2>&1 | grep -q "Signature=adhoc" || fail "The app is not ad-hoc signed."

sBadLibs="$(otool -L "$sExe" | awk '/^[[:space:]]/{ print $1 }' | sort -u | grep -vE '^(/System/|/usr/lib/|@rpath/|@executable_path/)' || true)"
[ -z "$sBadLibs" ] || fail "BeesNES links to libraries that users will not have:
$sBadLibs"

for sNeed in "Palettes" "Database/nes20db.zip" "Cheats/Cheats.zip" "Licenses/BeesNES license.txt"; do
	[ -e "$sRes/$sNeed" ] || fail "Missing from the app: Contents/Resources/$sNeed"
done
sPlistVersion="$(/usr/libexec/PlistBuddy -c "Print :CFBundleShortVersionString" "$sApp/Contents/Info.plist")"
[ "$sPlistVersion" = "$sVersion" ] || fail "Info.plist has version $sPlistVersion, expected $sVersion."
sMinOs="$(/usr/libexec/PlistBuddy -c "Print :LSMinimumSystemVersion" "$sApp/Contents/Info.plist" 2>/dev/null || echo "?")"
echo "Version $sPlistVersion, minimum macOS $sMinOs"

step "Packaging"
sed "s/__VERSION__/v$sVersion/" "$sScriptDir/Read Me First.txt" > "$sStage/Read Me First.txt"
ditto "$sRes/Licenses" "$sStage/Licenses"
( cd "$sWork" && ditto -c -k --sequesterRsrc --keepParent "$sName" "$sZip" )
( cd "$sOutDir" && shasum -a 256 "$sName.zip" > "$sName.zip.sha256" )

step "Done"
echo "$sZip"
cat "$sZip.sha256"
echo
echo "To publish:  bash Tools/macOS/publish-github-release.sh"
