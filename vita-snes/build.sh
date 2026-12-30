#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:=/home/halwa/vitasdk}"
export VITASDK PATH="$VITASDK/bin:$PATH"
test -x "$VITASDK/bin/arm-vita-eabi-gcc" || { echo "Install VitaSDK and set VITASDK" >&2; exit 1; }
test -f emulator/snes9x2005/Makefile || { echo "Snes9x 2005 checkout missing" >&2; exit 1; }
revision=a79dfe9047e7fec58808aefe48ad2bf499c7af11
test "$(git -C emulator/snes9x2005 rev-parse HEAD)" = "$revision" || { echo "Unexpected Snes9x revision; use $revision" >&2; exit 1; }
if [[ ! -d audit-src/libvita2d/.git ]]; then
  mkdir -p audit-src
  git clone https://github.com/xerpi/libvita2d.git audit-src/libvita2d
  git -C audit-src/libvita2d checkout --detach a8f15ab09d5233f0a4e4ad0e8f6ade0da888cbed
fi
test "$(git -C audit-src/libvita2d rev-parse HEAD)" = a8f15ab09d5233f0a4e4ad0e8f6ade0da888cbed || { echo "Unexpected libvita2d revision" >&2; exit 1; }
if [[ ! -f audit-src/libvita2d/libvita2d/libvita2d.a ]]; then
  make -C audit-src/libvita2d/libvita2d -j2 CFLAGS="-Wl,-q -Wall -O3 -Iinclude -I$VITASDK/arm-vita-eabi/include/freetype2 -ffat-lto-objects -flto -include math.h"
fi
mkdir -p build-snes/core
git -C emulator/snes9x2005 archive HEAD | tar -x -C build-snes/core
make -C build-snes/core -j2 platform=vita GIT_VERSION="$(git -C emulator/snes9x2005 rev-parse --short HEAD)"
cmake -S vita-snes -B build-snes -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake"
cmake --build build-snes --parallel 2
