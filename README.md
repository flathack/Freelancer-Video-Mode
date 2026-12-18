# FL Video Mode

![FL Video Mode Preview](FL-Video-Mode_v0.1.0_preview.png)

A standalone cinematic camera & video mode plugin (`VideoMode.dll`) for **Vanilla Freelancer (1.0 / 1.1)**, **Freelancer HD Edition**, and vanilla-based mods. Integrates directly into the standard Freelancer HUD without modifying `Freelancer.exe` or game data files.

Compatible with Direct3D 8, DXWrapper, d3d8to9, dgVoodoo2, FLAR, and Wine/Proton.

---

## Installation

1. Download the latest release ZIP from **Releases**.
2. Copy `EXE\VideoMode.dll` and `EXE\VideoMode.ini` into your Freelancer `EXE\` folder.
3. Open `EXE\dacom.ini` and add `VideoMode.dll` at the end of the `[Libraries]` section:
   ```ini
   [Libraries]
   ...
   VideoMode.dll
   ```
4. Launch Freelancer. While flying in space, a compact **VIDEO** button appears in the top-left corner.

**For Mod Owners:** You can bundle `EXE\VideoMode.dll`, `EXE\VideoMode.ini`, and the `dacom.ini` entry directly with your mod. Do not add it to `dacomsrv.ini` (server-side) - the plugin also detects `FLServer.exe` and stays inactive automatically. Custom mod soundtracks in `DATA\AUDIO\music.ini` are picked up automatically.

---

## Controls

| Input | Action |
|---|---|
| **VIDEO** button | Start Video Mode immediately |
| **Settings** button | Open settings panel (drag title bar to move) |
| **F10** | Show / hide the VIDEO button |
| **F9** | Quick start / stop Video Mode |
| **Esc** | Exit Video Mode (without opening the pause menu) |
| **Mouse to top-left** | Reveal golden **X** exit button while filming |
| **Mouse wheel** *(SP, while filming)* | Adjust cruise speed live (`±25 m/s`, `Shift ±1`, `Ctrl ±250`) |

---

## Features

- **Camera** - Hide HUD completely, or keep cockpit/ship without HUD. Choose **Pilot**, **Chase cam**, or **NPC follow** (target any NPC ship while still flying your own). Configurable viewpoint, distance, elevation, orbit speed, quaternion smoothing, and ship lights toggle.
- **Audio** - Mute own ship sounds, toggle NPC background chatter, and pick any track from `DATA\AUDIO\music.ini`.
- **Flight *(Singleplayer only)*** - Custom cruise speed (`1-5,000 m/s`), turn rate, side/vertical strafe strength, NPC stealth, ghost mode (no collisions), and god mode.

**Multiplayer Safe:** All Flight & physics overrides are automatically locked in Multiplayer. Camera, HUD-hiding, lighting, and audio features remain available.

---

## Configuration (`EXE\VideoMode.ini`)

- `Language = en` - `en` (English, default), `de` (German), or `auto` (Windows language)
- `ShowButton = 1` - Show (`1`) or hide (`0`) the VIDEO button at startup
- `PosX` / `PosY` - Panel position (saved automatically when dragged)
- `ToggleButtonKey = F10` / `QuickStartKey = F9` - Custom hotkeys (`F1`-`F12`, `Insert`, `Home`, `Pause`, `Scroll`, or `none`)

---

## Uninstall

Remove `VideoMode.dll` from `EXE\dacom.ini` and delete `VideoMode.dll` and `VideoMode.ini` from your `EXE\` folder.
