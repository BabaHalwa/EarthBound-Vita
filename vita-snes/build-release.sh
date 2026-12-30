#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:=/home/halwa/vitasdk}"
export VITASDK PATH="$VITASDK/bin:$PATH"
core=third-party/snes9x2005
vita2d=third-party/libvita2d/libvita2d
build=build-earthbound-release
[[ $(cat "$core/REVISION") == a79dfe9047e7fec58808aefe48ad2bf499c7af11 ]]
[[ $(cat third-party/libvita2d/REVISION) == a8f15ab09d5233f0a4e4ad0e8f6ade0da888cbed ]]
make -C "$vita2d" -j2 CFLAGS="-Wl,-q -Wall -O3 -Iinclude -I$VITASDK/arm-vita-eabi/include/freetype2 -ffat-lto-objects -flto -include math.h"
mkdir -p "$build/core" "$build/media"
cp -a "$core/." "$build/core/"
python3 vita-snes/host_overdraw_patch.py "$build/core"
make -C "$build/core" -j2 platform=vita GIT_VERSION=a79dfe9
bash vita-snes/prepare_media.sh "$build/media"
cmake -S vita-snes -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DEARTHBOUND_FRONTEND=ON -DEARTHBOUND_WIDE_EXPERIMENT=ON -DEARTHBOUND_RELEASE=ON -Dvita2d="$PWD/$vita2d"
cmake --build "$build" --parallel 2
