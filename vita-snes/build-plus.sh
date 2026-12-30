#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:=/home/halwa/vitasdk}"
export VITASDK PATH="$VITASDK/bin:$PATH"
revision=a79dfe9047e7fec58808aefe48ad2bf499c7af11
test -x "$VITASDK/bin/arm-vita-eabi-gcc"
test "$(git -C emulator/snes9x2005 rev-parse HEAD)" = "$revision" || { echo "Unexpected Snes9x revision" >&2; exit 1; }
test "$(git -C audit-src/libvita2d rev-parse HEAD)" = a8f15ab09d5233f0a4e4ad0e8f6ade0da888cbed || { echo "Build the pinned libvita2d with vita-snes/build.sh first" >&2; exit 1; }
test -f audit-src/libvita2d/libvita2d/libvita2d.a || { echo "Build libvita2d with vita-snes/build.sh first" >&2; exit 1; }
mkdir -p build-snes-plus/core
git -C emulator/snes9x2005 archive "$revision" | tar -x -C build-snes-plus/core
make -C build-snes-plus/core -j2 platform=vita USE_BLARGG_APU=1 GIT_VERSION="${revision:0:7}"
cmake -S vita-snes -B build-snes-plus -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DEARTHBOUND_PLUS=ON
cmake --build build-snes-plus --parallel 2
