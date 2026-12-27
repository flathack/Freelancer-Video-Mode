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
  - F11               -> Save a screenshot (also via the Screenshot button)
  - Esc               -> Exit Video Mode (without opening the pause menu)
  - Mouse to top-left -> Reveals the golden "X" exit button

--------------------------------------------------------------------------------
FEATURES
--------------------------------------------------------------------------------
[Camera]
  - Keep cockpit / ship without HUD
  - Camera mode: Pilot / Chase cam / NPC follow (target any NPC ship) /
    Free camera / Camera path (see below)
  - Viewpoint (Behind / Right / Front / Left), Distance (60–300%),
    Elevation (-30°..70°), Orbit speed (-24..24°/s), Smoothing (Quaternion Slerp)
  - Ship lights toggle

[Free camera and camera path]
  Free camera: fly the camera by hand while filming.
  Camera path: set points once, the camera glides smoothly through them.
    1. Settings > Camera > Camera mode "Camera path" > "Set points"
    2. Fly the camera to the beginning, press Enter. Move on, Enter again, etc.
    3. Esc, choose the duration, start Video Mode. At the last point the video
       ends by itself, and with it the OBS recording.
  Keys       : WASD move, E/Q up/down, mouse look, wheel speed, Shift fast,
               arrow left/right tilt, Enter set point, Backspace remove last point
               (your ship keeps its course and speed meanwhile)
  Attached to: "Space" keeps the path where it is. With "My ship" the camera
               moves along with your ship, e.g. to circle it.
  Look at    : "Free" = direction of the points, "My ship" = ship in the center
  Preview    : plays the path without recording
  Saved      : 9 paths per star system and 9 for the ship, in
               EXE\VideoMode_Paths.ini
  In multiplayer the camera stays within 2 km of your own ship.

[Audio]
  - Own ship sounds toggle (spatial + thruster sounds)
  - NPC chatter toggle (background positional radio)
  - Soundtrack picker (dynamically loaded from DATA\AUDIO\music.ini)

[Capture]
  - PNG screenshots without HUD, saved to SCREENSHOTS in your Freelancer folder
  - Record with OBS: starts and stops an OBS recording together with Video Mode
    (OBS 28 or newer: Tools > WebSocket Server Settings > Enable WebSocket
    server, then enter its password as ObsPassword in VideoMode.ini)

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
  - UiScale = 0        (panel size, 0 = automatic, or e.g. 1.5)
  - ScreenshotKey / ScreenshotDir, ObsRecording / ObsHost / ObsPort / ObsPassword
  - ToggleButtonKey    (default: F10) / QuickStartKey (default: F9)

--------------------------------------------------------------------------------
UNINSTALL
--------------------------------------------------------------------------------
Remove "VideoMode.dll" from EXE\dacom.ini and delete VideoMode.dll and
VideoMode.ini and VideoMode_Paths.ini from your EXE folder.
