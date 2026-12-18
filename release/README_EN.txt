================================================================================
  Freelancer Video Mode (Standalone Vanilla Plugin)
================================================================================

A standalone DLL plugin for Vanilla Freelancer (1.0 / 1.1) that adds a full
cinematic video & camera mode directly into the standard Freelancer interface —
no game executable or data file modifications required.

--------------------------------------------------------------------------------
INSTALLATION
--------------------------------------------------------------------------------
1. Copy the files from the "EXE\" folder into your Freelancer "EXE" directory
   (e.g. C:\Program Files\Microsoft Games\Freelancer\EXE\):
      - VideoMode.dll
      - VideoMode.ini

2. Open "EXE\dacom.ini" in a text editor and add the following line at the end
   of the [Libraries] section:

      VideoMode.dll

3. Save and launch Freelancer normally.

Note: Do NOT add VideoMode.dll to dacomsrv.ini (dedicated server).

--------------------------------------------------------------------------------
CONTROLS
--------------------------------------------------------------------------------
While flying in space, a compact "VIDEO" button appears in the top-left corner:
  - Click "VIDEO"     -> Start Video Mode immediately
  - Click "Settings"  -> Open the settings panel (drag title bar to reposition)
  - F10               -> Show / hide the VIDEO button
  - F9                -> Quick start / stop Video Mode
  - Esc               -> Exit Video Mode (without opening the pause menu)
  - Mouse to top-left -> Reveals the golden "X" exit button

--------------------------------------------------------------------------------
FEATURES
--------------------------------------------------------------------------------
[Camera]
  - Keep cockpit / ship without HUD
  - Camera mode: Pilot / Chase cam / NPC follow (target any NPC ship)
  - Viewpoint (Behind / Right / Front / Left), Distance (60–300%),
    Elevation (-30°..70°), Orbit speed (-24..24°/s), Smoothing (Quaternion Slerp)
  - Ship lights toggle

[Audio]
  - Own ship sounds toggle (spatial + thruster sounds)
  - NPC chatter toggle (background positional radio)
  - Soundtrack picker (dynamically loaded from DATA\AUDIO\music.ini)

[Flight]  (Singleplayer only — automatically locked in Multiplayer)
  - Cruise speed presets (Auto, 100–5,000 m/s) + live mouse wheel adjustment
    while filming (±25 m/s, Shift ±1 m/s, Ctrl ±250 m/s)
  - Turn rate (25–150%), Side & Vertical strafe strength (0–100%)
  - NPC stealth, Ghost mode (no collisions), God mode (invincibility)

--------------------------------------------------------------------------------
CONFIGURATION (EXE\VideoMode.ini)
--------------------------------------------------------------------------------
  - Language = en      (en = English, de = German, auto = Windows language)
  - ShowButton = 1     (1 = show VIDEO button at startup, 0 = hidden until F10)
  - PosX / PosY        (panel position, saved automatically when dragged)
  - ToggleButtonKey    (default: F10) / QuickStartKey (default: F9)

--------------------------------------------------------------------------------
UNINSTALL
--------------------------------------------------------------------------------
Remove "VideoMode.dll" from EXE\dacom.ini and delete VideoMode.dll and
VideoMode.ini from your EXE folder.
