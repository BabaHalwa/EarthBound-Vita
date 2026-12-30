#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${VITASDK:=/home/halwa/vitasdk}"
export VITASDK PATH="$VITASDK/bin:$PATH"
revision=a79dfe9047e7fec58808aefe48ad2bf499c7af11
core=emulator/snes9x2005
[[ -d "$core/.git" ]] || core=audit-src/snes9x2005
test "$(git -C "$core" rev-parse HEAD)" = "$revision"
test -f audit-src/libvita2d/libvita2d/libvita2d.a || { echo "Build libvita2d with vita-snes/build-frontend.sh first" >&2; exit 1; }
bash vita-snes/prepare_media.sh
mkdir -p build-earthbound-wide/core
git -C "$core" archive "$revision" | tar -x -C build-earthbound-wide/core
python3 vita-snes/host_overdraw_patch.py build-earthbound-wide/core
make -C build-earthbound-wide/core -j2 platform=vita GIT_VERSION="${revision:0:7}"
cmake -S vita-snes -B build-earthbound-wide -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DEARTHBOUND_FRONTEND=ON -DEARTHBOUND_WIDE_EXPERIMENT=ON
cmake --build build-earthbound-wide --parallel 2
