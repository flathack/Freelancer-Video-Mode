# FL-VideoMode - Standalone Video Mode Plugin for Vanilla Freelancer

![FL Video Mode v0.1.0 Preview](FL-Video-Mode_v0.1.0_preview.png)

A standalone **32-bit DLL plugin (`VideoMode.dll`)** for **Vanilla Freelancer (1.0 / 1.1)** (including HD Edition and other vanilla-based setups). It adds a full cinematic video & camera mode directly into the standard Freelancer interface (Direct3D 8 / `rp8.dll`, compatible with DXWrapper, d3d8to9, dgVoodoo2, FLAR, and Proton/Wine) without modifying `Freelancer.exe` or game data files.

---

## Folder Structure

- `release/` — Ready-to-distribute mod package (`EXE/VideoMode.dll`, `EXE/VideoMode.ini`, `README_EN.txt`, `README_DE.txt`)
- `src/` — Self-contained C++17 source code with zero third-party runtime dependencies
  - `dllmain.cpp` — DACOM plugin entry point (automatically stays inactive on `FLServer.exe`)
  - `fl_addresses.h` — Verified retail Freelancer 1.0/1.1 addresses, struct layouts, and `common.dll`/`server.dll` exports
  - `fl_hooks.h/.cpp` — Byte-verified x86 trampolines, D3D8 capture (`rp8.dll` IAT + `DALib::Pipeline` fallback), and message-pump key handling
  - `d3d8_mini.h` — Minimal Direct3D 8 COM definitions (no legacy DX8 SDK required)
  - `video_mode.h/.cpp` — Camera smoothing (quaternion Slerp), chase/NPC follow cam, orbit, ship lights, audio/chatter/soundtrack, and Singleplayer flight controls
  - `overlay_ui.h/.cpp` — Native Direct3D 8 translucent HUD overlay (English default, optional German via `VideoMode.ini`, draggable, click-consuming)
  - `soundtrack.h/.cpp` — Dynamically reads all music tracks from `DATA\AUDIO\music.ini`
  - `config.h/.cpp` — `VideoMode.ini` configuration loader & position persistence
  - `i18n.h` — English & German UI strings
- `CMakeLists.txt`, `build_mingw.sh`, `build_msvc.bat` — Build scripts for Linux (MinGW-w64) and Windows (Visual Studio)

---

## Installation (Vanilla Freelancer)

1. Copy `release/EXE/VideoMode.dll` and `release/EXE/VideoMode.ini` into your Freelancer `EXE\` folder.
2. Open `EXE\dacom.ini` and add `VideoMode.dll` at the end of the `[Libraries]` section.
3. Launch Freelancer — while flying in space, a compact **VIDEO** button appears in the top-left corner (`F10` toggles visibility, `F9` quick-starts/stops Video Mode, `Esc` or the top-left `X` exits).

---

## Building from Source

### Linux (MinGW-w64 cross-compile)
```bash
chmod +x build_mingw.sh
./build_mingw.sh
```

### Windows (Visual Studio 2022, Win32 / x86)
```cmd
build_msvc.bat
```

Output is written to `release/EXE/VideoMode.dll` (statically linked, no extra runtime DLLs needed).

---

## Multiplayer Safety

In multiplayer, all camera, HUD-hiding, lighting, and audio features remain available (Pilot, Chase cam, NPC follow, smoothing, ship lights, own ship sounds, NPC chatter, soundtrack). All flight & physics overrides (cruise speed, turn rate, strafe strength, NPC stealth, ghost mode, god mode) are automatically locked to Singleplayer only.
