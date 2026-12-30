#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -d third-party/snes9x2005 ]]; then exec bash vita-snes/build-release.sh; fi
if [[ -d build-release-source/third-party/snes9x2005 ]]; then exec bash build-release-source/vita-snes/build-release.sh; fi
echo "Use the release source checkout with bundled third-party sources." >&2
exit 1
