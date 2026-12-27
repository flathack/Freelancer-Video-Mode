#pragma once

// German & English UI strings matching the REM Video Mode wording.

namespace i18n
{

enum class Lang
{
    English,
    German
};

struct Strings
{
    const wchar_t* Video;
    const wchar_t* Settings;
    const wchar_t* Reset;
    const wchar_t* Back;
    const wchar_t* On;
    const wchar_t* Off;
    const wchar_t* Auto;

    // Tabs
    const wchar_t* TabCamera;
    const wchar_t* TabAudio;
    const wchar_t* TabFlight;

    // Camera tab
    const wchar_t* KeepCockpit;
    const wchar_t* CameraMode;
    const wchar_t* ModePilot;
    const wchar_t* ModeChase;
    const wchar_t* ModeNpc;
    const wchar_t* SelectNpc;
    const wchar_t* Viewpoint;
    const wchar_t* ViewBehind;
    const wchar_t* ViewRight;
    const wchar_t* ViewFront;
    const wchar_t* ViewLeft;
    const wchar_t* Distance;
    const wchar_t* Elevation;
    const wchar_t* OrbitSpeed;
    const wchar_t* Smoothing;
    const wchar_t* DampNormal;
    const wchar_t* DampSoft;
    const wchar_t* DampCinematic;
    const wchar_t* DampQuick;
    const wchar_t* ShipLights;

    // Audio tab
    const wchar_t* OwnShipSounds;
    const wchar_t* NpcChatter;
    const wchar_t* Soundtrack;
    const wchar_t* SystemDefault;

    // Flight tab
    const wchar_t* LockedMp;
    const wchar_t* CruiseSpeed;
    const wchar_t* TurnRate;
    const wchar_t* SideStrafe;
    const wchar_t* VerticalStrafe;
    const wchar_t* NpcStealth;
    const wchar_t* GhostMode;
    const wchar_t* GodMode;

    // Footer & status
    const wchar_t* NpcLost;
    const wchar_t* StartVideo;
    const wchar_t* EscToExit;

    // Help view
    const wchar_t* HelpCamHead;
    const wchar_t* HelpCam1;
    const wchar_t* HelpCam2;
    const wchar_t* HelpCruiseHead;
    const wchar_t* HelpCruise1;
    const wchar_t* HelpCruise2;
    const wchar_t* HelpSoundHead;
    const wchar_t* HelpSound1;
    const wchar_t* HelpSound2;

    // Capture tab & messages
    const wchar_t* TabCapture;
    const wchar_t* TakeShot;
    const wchar_t* ShotSaved;
    const wchar_t* ShotsSaved;
    const wchar_t* ShotFailed;
    const wchar_t* RecordObs;
    const wchar_t* ObsHint;
    const wchar_t* ObsConnecting;
    const wchar_t* ObsNeedPassword;
    const wchar_t* ObsBadPassword;
    const wchar_t* ObsReady;
    const wchar_t* ObsRecording;
    const wchar_t* ObsSaving;
    const wchar_t* ObsStartFailed;
    const wchar_t* ObsLost;
    const wchar_t* ObsSaved;

    // Free camera & camera path
    const wchar_t* ModeFree;
    const wchar_t* ModePath;
    const wchar_t* AttachedTo;
    const wchar_t* AttachSpace;
    const wchar_t* AttachShip;
    const wchar_t* LookAt;
    const wchar_t* LookOwn;
    const wchar_t* LookShip;
    const wchar_t* FreeKeys1;
    const wchar_t* FreeKeys2;
    const wchar_t* Path;
    const wchar_t* PathPoint;
    const wchar_t* PathPoints;
    const wchar_t* PathEmpty;
    const wchar_t* SetPoints;
    const wchar_t* Duration;
    const wchar_t* SoftStartStop;
    const wchar_t* EndVideoAfter;
    const wchar_t* Preview;
    const wchar_t* DeletePath;
    const wchar_t* DeletePathSure;
    const wchar_t* EditorKeys1;
    const wchar_t* EditorKeys2;
    const wchar_t* PointsSet;
    const wchar_t* CameraSpeed;
    const wchar_t* PathNeedsPoints;
    const wchar_t* PathTooFar;
    const wchar_t* PathNotSaved;
};

inline const Strings& Get(Lang lang)
{
    static const Strings kEn = {
        L"VIDEO",
        L"Settings",
        L"Reset",
        L"Back",
        L"On",
        L"Off",
        L"Auto",

        L"Camera",
        L"Audio",
        L"Flight",

        L"Keep cockpit / ship without HUD",
        L"Camera mode",
        L"Pilot",
        L"Chase cam",
        L"NPC follow",
        L"Select an NPC ship",
        L"Viewpoint",
        L"Behind",
        L"Right side",
        L"Front",
        L"Left side",
        L"Distance",
        L"Elevation",
        L"Orbit speed",
        L"Smoothing",
        L"Normal",
        L"Soft",
        L"Cinematic",
        L"Quick",
        L"Ship lights",

        L"Own ship sounds",
        L"NPC chatter",
        L"Soundtrack",
        L"System default",

        L"Locked in multiplayer \u00B7 Singleplayer only",
        L"Cruise speed",
        L"Turn rate",
        L"Side strafe",
        L"Vertical strafe",
        L"NPC stealth",
        L"Ghost mode",
        L"God mode",

        L"NPC lost. Camera stopped.",
        L"Start video mode",
        L"Esc to exit \u00B7 F10 hides button",

        L"Camera and HUD",
        L"Pick your view before starting. Keep cockpit hides the HUD and preserves your current view.",
        L"For NPC follow, select a ship in the scanner. You still fly your own ship.",
        L"Cruise during filming",
        L"Wheel \u00B125 m/s \u00B7 Shift \u00B11 \u00B7 Ctrl \u00B1250",
        L"The wheel starts cruise (1\u20135,000 m/s). Flight options are Singleplayer only.",
        L"Sound and visibility",
        L"Chatter controls background radio. NPC stealth hides you from AI targeting.",
        L"The Capture tab has screenshots and OBS. Esc or X at the top left ends video mode.",

        L"Capture",
        L"Take screenshot",
        L"Screenshot saved: ",
        L" screenshots saved",
        L"Screenshot could not be saved",
        L"Record with OBS",
        L"Starts and stops OBS together with the video",
        L"OBS not found (is its WebSocket server on?)",
        L"Password missing: see VideoMode.ini",
        L"Wrong password: see VideoMode.ini",
        L"OBS is ready",
        L"OBS is recording",
        L"OBS is still saving the last recording",
        L"OBS could not start the recording. Look into OBS",
        L"Connection to OBS lost. Please check the recording",
        L"Recording saved: ",

        L"Free camera",
        L"Camera path",
        L"Attached to",
        L"Space",
        L"My ship",
        L"Look at",
        L"Free",
        L"My ship",
        L"WASD move \u00B7 E/Q up/down \u00B7 Mouse look",
        L"Wheel speed \u00B7 Shift fast \u00B7 Arrows \u2190 \u2192 tilt",
        L"Path",
        L"point",
        L"points",
        L"empty",
        L"Set points",
        L"Duration",
        L"Soft start and stop",
        L"End video at the last point",
        L"Preview",
        L"Delete path",
        L"Really delete?",
        L"WASD move  \u00B7  E/Q up/down  \u00B7  Mouse look  \u00B7  Wheel speed  \u00B7  Shift fast  \u00B7  \u2190 \u2192 tilt",
        L"Enter: set point  \u00B7  Backspace: remove last point  \u00B7  Esc: done",
        L"Points",
        L"Speed",
        L"Camera path is empty. Use \"Set points\" first",
        L"Multiplayer: the path must stay within 2 km of your ship",
        L"The path could not be saved to VideoMode_Paths.ini"
    };

    static const Strings kDe = {
        L"VIDEO",
        L"Einstellungen",
        L"Zur\u00FCcksetzen",
        L"Zur\u00FCck",
        L"An",
        L"Aus",
        L"Auto",

        L"Kamera",
        L"Audio",
        L"Flug",

        L"Cockpit / Schiff ohne HUD",
        L"Kameramodus",
        L"Pilot",
        L"Verfolgerkamera",
        L"NPC folgen",
        L"NPC-Schiff ausw\u00E4hlen",
        L"Blickwinkel",
        L"Von hinten",
        L"Von rechts",
        L"Von vorne",
        L"Von links",
        L"Distanz",
        L"H\u00F6henwinkel",
        L"Umlauftempo",
        L"Gl\u00E4ttung",
        L"Normal",
        L"Sanft",
        L"Filmisch",
        L"Schnell",
        L"Schiffslichter",

        L"Eigene Schiffsger\u00E4usche",
        L"NPC-Funk",
        L"Soundtrack",
        L"Systemstandard",

        L"Im Multiplayer gesperrt \u00B7 Nur Einzelspieler",
        L"Reisetempo",
        L"Drehrate",
        L"Seitenschub",
        L"Vertikalschub",
        L"NPC-Tarnung",
        L"Geistermodus",
        L"Unverwundbar",

        L"NPC verloren. Kamera gestoppt.",
        L"Videomodus starten",
        L"Beenden mit Esc \u00B7 F10 blendet Button aus",

        L"Kamera und HUD",
        L"W\u00E4hle vor dem Start deine Ansicht. Mit dem H\u00E4kchen bleibt Cockpit/Schiff ohne HUD sichtbar.",
        L"F\u00FCr die NPC-Kamera ein Schiff im Scanner w\u00E4hlen. Du steuerst dein eigenes Schiff weiter.",
        L"Reiseflug beim Filmen",
        L"Mausrad \u00B125 m/s \u00B7 Umschalt \u00B11 \u00B7 Strg \u00B1250",
        L"Das Rad startet den Reiseflug (1\u20135.000 m/s). Flugoptionen sind nur im Einzelspieler aktiv.",
        L"Ton und Sichtbarkeit",
        L"Funk steuert Hintergrundgespr\u00E4che. NPC-Tarnung verbirgt dich vor KI-Zielen.",
        L"Reiter Aufnahme: Screenshots und OBS. Esc oder X links oben beendet den Videomodus.",

        L"Aufnahme",
        L"Screenshot machen",
        L"Screenshot gespeichert: ",
        L" Screenshots gespeichert",
        L"Screenshot konnte nicht gespeichert werden",
        L"Mit OBS aufnehmen",
        L"Startet und stoppt OBS zusammen mit dem Video",
        L"OBS nicht gefunden (WebSocket-Server an?)",
        L"Passwort fehlt: siehe VideoMode.ini",
        L"Falsches Passwort: siehe VideoMode.ini",
        L"OBS ist bereit",
        L"OBS nimmt auf",
        L"OBS speichert noch die letzte Aufnahme",
        L"OBS konnte die Aufnahme nicht starten. Bitte in OBS nachsehen",
        L"Verbindung zu OBS verloren. Bitte die Aufnahme pr\u00fcfen",
        L"Aufnahme gespeichert: ",

        L"Freie Kamera",
        L"Kamerafahrt",
        L"Befestigt an",
        L"Weltraum",
        L"Mein Schiff",
        L"Blick auf",
        L"Frei",
        L"Mein Schiff",
        L"WASD bewegen \u00B7 E/Q hoch/runter \u00B7 Maus: umsehen",
        L"Mausrad: Tempo \u00B7 Umschalt: schnell \u00B7 \u2190 \u2192 neigen",
        L"Fahrt",
        L"Punkt",
        L"Punkte",
        L"leer",
        L"Punkte setzen",
        L"Dauer",
        L"Sanft anfahren und bremsen",
        L"Video am letzten Punkt beenden",
        L"Vorschau",
        L"Fahrt l\u00F6schen",
        L"Wirklich l\u00F6schen?",
        L"WASD bewegen \u00B7 E/Q hoch/runter \u00B7 Maus: umsehen \u00B7 Mausrad: Tempo \u00B7 Umschalt: schnell \u00B7 \u2190 \u2192 neigen",
        L"Enter: Punkt setzen  \u00B7  R\u00FCcktaste: letzten Punkt entfernen  \u00B7  Esc: fertig",
        L"Punkte",
        L"Tempo",
        L"Die Kamerafahrt ist leer. Erst \u201EPunkte setzen\u201C",
        L"Multiplayer: Die Fahrt darf h\u00F6chstens 2 km vom Schiff weg sein",
        L"Die Fahrt konnte nicht in VideoMode_Paths.ini gespeichert werden"
    };

    return (lang == Lang::German) ? kDe : kEn;
}

} // namespace i18n
