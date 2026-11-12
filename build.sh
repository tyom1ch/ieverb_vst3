#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CONFIG="${1:-Release}"   # ./build.sh Debug
cmake -S "$ROOT" -B "$ROOT/build" -G Ninja -DCMAKE_BUILD_TYPE="$CONFIG"
cmake --build "$ROOT/build" --target InternetReverbExplorer_VST3 InternetReverbExplorer_Standalone -j "$(nproc)"
