#!/usr/bin/env bash

# Packages an installed Homebird build for macOS as a disk image, ad-hoc signed. Without a Developer ID the app is not
# notarized, so Gatekeeper asks the user to allow it once (System Settings > Privacy & Security > Open Anyway).
#
# Usage: package-macos.sh INSTALL_DIRECTORY VERSION OUTPUT_DIRECTORY
# INSTALL_DIRECTORY holds the output of `cmake --install` of a Distribution build (bundle/Ladybird.app).

set -euo pipefail

if [ "$#" -ne 3 ]; then
    echo "Usage: $0 INSTALL_DIRECTORY VERSION OUTPUT_DIRECTORY" >&2
    exit 1
fi

install_directory=$(cd "$1" && pwd)
version=$2
mkdir -p "$3"
output_directory=$(cd "$3" && pwd)
source_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)

staging=$(mktemp -d)
trap 'rm -rf "${staging}"' EXIT

# The build names the bundle after the code name, which stays Ladybird so that upstream merges stay clean.
app="${staging}/Homebird.app"
cp -R "${install_directory}/bundle/Ladybird.app" "${app}"

# Sign the inside out: every library and executable, then the bundle with the entitlements that the browser needs.
find "${app}/Contents" -type f \( -name '*.dylib' -o -perm -u+x \) -print0 |
    while IFS= read -r -d '' file; do
        if file -b "${file}" | grep -q 'Mach-O'; then
            codesign --force --sign - --timestamp=none "${file}"
        fi
    done
if [ -d "${app}/Contents/Frameworks" ]; then
    find "${app}/Contents/Frameworks" -maxdepth 1 -name '*.framework' -print0 |
        xargs -0 -I{} codesign --force --sign - --timestamp=none {}
fi
codesign --force --sign - --timestamp=none --entitlements "${source_dir}/Meta/Entitlements.plist" "${app}"
codesign --verify --deep --strict --verbose=2 "${app}"

ln -s /Applications "${staging}/Applications"

image="${output_directory}/homebird-${version}-macOS-arm64.dmg"
hdiutil create -volname "Homebird ${version}" -srcfolder "${staging}" -fs HFS+ -format UDZO -ov "${image}"
ls -l "${image}"
