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
| **F11** or **Screenshot** button | Save a PNG screenshot without HUD, using the selected camera |
| **Esc** | Exit Video Mode (without opening the pause menu) |
| **Mouse to top-left** | Reveal golden **X** exit button while filming |
| **Mouse wheel** *(SP, while filming)* | Adjust cruise speed live (`±25 m/s`, `Shift ±1`, `Ctrl ±250`) |

---

## Features

- **Camera** - Hide HUD completely, or keep cockpit/ship without HUD. Choose **Pilot**, **Chase cam**, **NPC follow** (target any NPC ship while still flying your own), **Free camera**, or **Camera path** (see below). Configurable viewpoint, distance, elevation, orbit speed, quaternion smoothing, and ship lights toggle.
- **Audio** - Mute own ship sounds, toggle NPC background chatter, and pick any track from `DATA\AUDIO\music.ini`.
- **Capture** - PNG screenshots at full resolution, and automatic recording with OBS Studio (see below).
- **Flight *(Singleplayer only)*** - Custom cruise speed (`1-5,000 m/s`), turn rate, side/vertical strafe strength, NPC stealth, ghost mode (no collisions), and god mode.

**Multiplayer Safe:** All Flight & physics overrides are automatically locked in Multiplayer. Camera, HUD-hiding, lighting, and audio features remain available. The free camera and camera paths stay within 2 km of your own ship there.

---

## Free Camera and Camera Paths

**Free camera:** fly the camera by hand while filming. **Camera path:** set points in space once, and the camera glides smoothly through them.

1. In **Settings > Camera**, click **Camera mode** until it says **Camera path**, then click **Set points**.
2. Fly the camera to where the shot begins and press **Enter**. Move on, press **Enter** again, and so on. The path is drawn in the picture.
3. Press **Esc**, choose the **Duration** and start Video Mode. At the last point the video ends by itself, and with it the OBS recording.

| Input | Free camera / setting points |
|---|---|
| **W A S D**, **E / Q** | Move, up / down |
| **Mouse** | Look around |
| **Mouse wheel**, **Shift** | Speed, four times as fast |
| **Arrow left / right** | Tilt the camera |
| **Enter** / **Backspace** | Set a point / remove the last one |

Your own ship keeps its course and speed meanwhile.

- **Attached to:** *Space* keeps the path where it is. With *My ship* the camera moves along with your ship, for example to circle it in flight.
- **Look at:** *Free* uses the direction of each point, *My ship* always keeps your ship in the center.
- **Preview** plays the path without recording. A path with a single point is a fixed camera.

There are 9 paths for every star system and 9 for your ship. They are saved in `EXE\VideoMode_Paths.ini`.

---

## Screenshots

Screenshots are saved to `SCREENSHOTS` in your Freelancer folder. If that folder is not writable, they go to `Documents\My Games\Freelancer\Screenshots`. In flight, the HUD disappears for a moment and the picture is taken with the camera selected in the panel. While filming, on bases and in menus the picture is taken as it is.

---

## Recording with OBS Studio (28 or newer)

With this option, starting Video Mode also starts the OBS recording, and leaving it stops the recording.

1. In OBS, set up a scene that captures the game and check that a normal recording works.
2. Open **Tools > WebSocket Server Settings**, tick **Enable WebSocket server** and copy the password (**Show Connect Info**).
3. Enter it in `EXE\VideoMode.ini` as `ObsPassword = ...`
4. In the game, open **Settings > Capture** and switch on **Record with OBS**. The panel shows **OBS is ready**.

The dot next to **VIDEO** is green when OBS is connected. If it is not, Video Mode does not start, so that no scene goes unrecorded. If the connection breaks while filming, Video Mode ends and tells you. The password is stored as plain text; the connection stays on your own computer unless you change `ObsHost`.

---

## Configuration (`EXE\VideoMode.ini`)

- `Language = en` - `en` (English, default), `de` (German), or `auto` (Windows language)
- `ShowButton = 1` - Show (`1`) or hide (`0`) the VIDEO button at startup
- `PosX` / `PosY` - Panel position (saved automatically when dragged)
- `UiScale = 0` - Panel size: `0` = automatic (double size at 4K), or a fixed value like `1.5`
- `ScreenshotDir =` - Other folder for screenshots
- `ObsRecording`, `ObsHost`, `ObsPort`, `ObsPassword` - OBS connection
- `ToggleButtonKey = F10` / `QuickStartKey = F9` / `ScreenshotKey = F11` - Custom hotkeys (`F1`-`F12`, `Insert`, `Home`, `Pause`, `Scroll`, or `none`)

---

## Uninstall

Remove `VideoMode.dll` from `EXE\dacom.ini` and delete `VideoMode.dll`, `VideoMode.ini` and `VideoMode_Paths.ini` from your `EXE\` folder.
