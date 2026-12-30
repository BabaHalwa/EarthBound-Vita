#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:=/home/halwa/vitasdk}"
export VITASDK PATH="$VITASDK/bin:$PATH"
revision=a79dfe9047e7fec58808aefe48ad2bf499c7af11
core=emulator/snes9x2005
if [[ ! -d "$core/.git" ]]; then
  core=audit-src/snes9x2005
  if [[ ! -d "$core/.git" ]]; then
    mkdir -p audit-src
    git clone https://github.com/libretro/snes9x2005.git "$core"
    git -C "$core" checkout --detach "$revision"
  fi
fi
test -x "$VITASDK/bin/arm-vita-eabi-gcc" || { echo "Install VitaSDK and set VITASDK" >&2; exit 1; }
test "$(git -C "$core" rev-parse HEAD)" = "$revision" || { echo "Snes9x checkout is not the pinned revision" >&2; exit 1; }
if [[ -n "$(git -C "$core" status --porcelain)" ]]; then echo "Note: the build uses committed core files only; local changes are not included." >&2; fi
if [[ ! -d audit-src/libvita2d/.git ]]; then
  mkdir -p audit-src
  git clone https://github.com/xerpi/libvita2d.git audit-src/libvita2d
  git -C audit-src/libvita2d checkout --detach a8f15ab09d5233f0a4e4ad0e8f6ade0da888cbed
fi
test "$(git -C audit-src/libvita2d rev-parse HEAD)" = a8f15ab09d5233f0a4e4ad0e8f6ade0da888cbed || { echo "Unexpected libvita2d revision" >&2; exit 1; }
if [[ ! -f audit-src/libvita2d/libvita2d/libvita2d.a ]]; then
  make -C audit-src/libvita2d/libvita2d -j2 CFLAGS="-Wl,-q -Wall -O3 -Iinclude -I$VITASDK/arm-vita-eabi/include/freetype2 -ffat-lto-objects -flto -include math.h"
fi
mkdir -p build-earthbound/core
git -C "$core" archive "$revision" | tar -x -C build-earthbound/core
make -C build-earthbound/core -j2 platform=vita GIT_VERSION="${revision:0:7}"
cmake -S vita-snes -B build-earthbound -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DEARTHBOUND_FRONTEND=ON
cmake --build build-earthbound --parallel 2
