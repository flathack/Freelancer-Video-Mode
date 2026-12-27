#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DLL="$DIR/release/EXE/VideoMode.dll"
mkdir -p "$DIR/release/EXE"

OBJ_DIR="$(mktemp -d)"
trap 'rm -rf "$OBJ_DIR"' EXIT

FILES=(dllmain config soundtrack fl_hooks video_mode camera_path free_camera path_store
       overlay_ui screenshot obs_protocol obs_client)
PIDS=()
for f in "${FILES[@]}"; do
    i686-w64-mingw32-g++ -c -std=c++17 -O2 -Wall -Wextra -DWIN32_LEAN_AND_MEAN -DNOMINMAX -ffile-prefix-map="$DIR"=. \
        "$DIR/src/$f.cpp" -o "$OBJ_DIR/$f.o" &
    PIDS+=($!)
done
for pid in "${PIDS[@]}"; do wait "$pid"; done

i686-w64-mingw32-g++ -shared -static -static-libgcc -static-libstdc++ -Wl,--kill-at -s \
    "$OBJ_DIR"/*.o \
    -luser32 -lgdi32 -lshell32 -lws2_32 -o "$OUT_DLL"

echo "Built: $OUT_DLL"
ls -lh "$OUT_DLL"
