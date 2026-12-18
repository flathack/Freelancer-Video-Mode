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
        L"Use an external recorder. Esc or X at the top left ends video mode."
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
        L"Extern aufnehmen. Esc oder X links oben beendet den Videomodus."
    };

    return (lang == Lang::German) ? kDe : kEn;
}

} // namespace i18n
