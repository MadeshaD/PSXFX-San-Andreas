#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
python3 tools/embed_shaders.py
"${CXX:-i686-w64-mingw32-g++}" -std=c++17 -O2 -fno-rtti -ffunction-sections -fdata-sections -Wall -Wextra -Werror \
  -shared -static -mstackrealign src/plugin.cpp -o PSXFX.SA.asi \
  -Wl,--kill-at,--gc-sections,--no-insert-timestamp -s
