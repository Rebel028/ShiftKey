#!/usr/bin/env bash
# Usage: ./build.sh [Release|Debug]   macOS (Apple Silicon) counterpart of build.bat. Build the UI first (cd ui && npm ci && npm run build).
# JUCE copies the plugin to ~/Library/Audio/Plug-Ins/{VST3,Components} on macOS. AU check: auval -v aumf Shky Rb28
set -euo pipefail
cd "$(dirname "$0")"
CFG=${1:-Release}
VCPKG_ROOT=${VCPKG_ROOT:-$HOME/vcpkg}
if [ "$(uname -s)-$(uname -m)" != Darwin-arm64 ]; then echo "build.sh: only Apple Silicon (Darwin-arm64) is set up" >&2; exit 1; fi
# shortcut: ports/juce declares "supports": "windows & x64"; drop --allow-unsupported once that is widened.
cmake -S . -B "build/$CFG" -G Ninja -DCMAKE_BUILD_TYPE="$CFG" -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_TARGET_TRIPLET=arm64-osx -DVCPKG_INSTALL_OPTIONS=--allow-unsupported
cmake --build "build/$CFG"
echo "BUILD OK ($CFG)"
