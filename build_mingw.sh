#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DLL="$DIR/release/EXE/VideoMode.dll"
mkdir -p "$DIR/release/EXE"

i686-w64-mingw32-g++ \
    -shared -std=c++17 -O2 -Wall -Wextra \
    -DWIN32_LEAN_AND_MEAN -DNOMINMAX \
    -static -static-libgcc -static-libstdc++ -Wl,--kill-at -s \
    "$DIR/src/dllmain.cpp" \
    "$DIR/src/config.cpp" \
    "$DIR/src/soundtrack.cpp" \
    "$DIR/src/fl_hooks.cpp" \
    "$DIR/src/video_mode.cpp" \
    "$DIR/src/overlay_ui.cpp" \
    -luser32 -lgdi32 \
    -o "$OUT_DLL"

echo "Built: $OUT_DLL"
ls -lh "$OUT_DLL"
