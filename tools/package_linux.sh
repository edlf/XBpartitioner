#!/bin/sh
# Builds fatxtool and fatxgui (Release) and zips them with the README:
# dist/xbpartitioner-tools-linux-<version>.zip, the version from git describe.
# Needs what the CMake build needs (a C++17 compiler, CMake, Qt 6) and zip.
# fatxgui uses the system's Qt 6, so it runs where Qt 6 Widgets is installed.

set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
build="$root/build/package-linux"
dist="$root/dist"

if ! command -v zip >/dev/null 2>&1; then
    echo "zip not found (on Debian or Ubuntu: sudo apt install zip)" >&2
    exit 1
fi

cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DFATX_BUILD_TESTS=OFF
cmake --build "$build" -j

version=$(git -C "$root" describe --tags --always --dirty 2>/dev/null || echo dev)
name="xbpartitioner-tools-linux-$version"
stage="$build/$name"

rm -rf "$stage"
mkdir -p "$stage" "$dist"
cp "$build/fatxtool" "$build/fatxgui" "$root/README.md" "$stage/"
strip "$stage/fatxtool" "$stage/fatxgui"

rm -f "$dist/$name.zip"
(cd "$build" && zip -r -q "$dist/$name.zip" "$name")
rm -rf "$stage"
echo "$dist/$name.zip"
