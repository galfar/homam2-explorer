#!/bin/bash
# Completes a folder that already has the packages of all systems: adds the source code, the release notes and checksums.
#
#   packaging/prepare-release.sh <folder> [tag]
#
# If a tag is given, it has to match the version in CMakeLists.txt.

set -euo pipefail

folder=$(cd "$1" && pwd)
tag=${2:-}
cd "$(dirname "$0")/.."

version=$(sed -n 's/^project(homam2-explorer VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
if [ -n "$tag" ] && [ "$tag" != "v$version" ]; then
  echo "The tag is $tag, but CMakeLists.txt has version $version" >&2
  exit 1
fi

name=homam2-explorer-$version
for package in windows-x64.zip macos-arm64.zip macos-x64.zip linux-x64.zip linux-x64.AppImage; do
  if [ ! -f "$folder/$name-$package" ]; then
    echo "Missing: $name-$package" >&2
    exit 1
  fi
done

# The archives that GitHub makes do not have the submodule.
if [ ! -f external/fheroes2/LICENSE ]; then
  echo "The fheroes2 submodule is missing" >&2
  exit 1
fi
git ls-files --recurse-submodules -z \
  | tar --create --gzip --null --files-from=- --transform "flags=r;s|^|$name/|" --file "$folder/$name-source.tar.gz"

(cd "$folder" && sha256sum "$name"-* > SHA256SUMS.txt)
# Not in the folder, because everything there is published.
sed "s/VERSION/$version/g" packaging/release-notes.md > "$folder.md"
