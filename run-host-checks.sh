#!/bin/bash
set -euo pipefail
mkdir -p build-overdraw-host
for name in interaction presentation_timing frontend_logic audio theme_palette atomic_storage; do
 c++ -std=c++17 -DEARTHBOUND_WIDE_EXPERIMENT -fsanitize=address,undefined -Ivita-snes -Igpsp-native vita-snes/${name}_test.cpp -o build-overdraw-host/$name -lz
 build-overdraw-host/$name
done
python3 vita-snes/test_wide_shortcut.py
EB_WIDE_TEST=1 python3 vita-snes/test_adapted_menu.py
python3 vita-snes/test_adapted_menu.py
python3 vita-snes/test_auto_worker.py
python3 vita-snes/test_presentation_policy.py
