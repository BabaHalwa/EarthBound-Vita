#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
rev=a79dfe9047e7fec58808aefe48ad2bf499c7af11
core=third-party/snes9x2005
if [[ -f "$core/REVISION" ]]; then
  test "$(cat "$core/REVISION")" = "$rev"
  mkdir -p build-overdraw-host/core
  cp -a "$core/." build-overdraw-host/core/
else
  core=emulator/snes9x2005
  test "$(git -C "$core" rev-parse HEAD)" = "$rev"
  mkdir -p build-overdraw-host/core
  git -C "$core" archive "$rev" | tar -x -C build-overdraw-host/core
fi
python3 vita-snes/host_overdraw_patch.py build-overdraw-host/core
make -C build-overdraw-host/core -j2 platform=unix
