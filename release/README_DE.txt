================================================================================
  Freelancer Video Mode (Standalone Vanilla-Plugin)
================================================================================

Ein eigenständiges DLL-Plugin für Vanilla Freelancer (1.0 / 1.1), das einen
kompletten kinoreifen Videomodus direkt in die normale Freelancer-Oberfläche
integriert — ohne Spielcode oder Spieldateien ersetzen zu müssen.

--------------------------------------------------------------------------------
INSTALLATION
--------------------------------------------------------------------------------
1. Kopiere die Dateien aus dem Ordner "EXE\" in den "EXE"-Ordner deiner
   Freelancer-Installation (z. B. C:\Programme\Microsoft Games\Freelancer\EXE\):
      - VideoMode.dll
      - VideoMode.ini

2. Öffne "EXE\dacom.ini" mit einem Texteditor (z. B. Notepad) und füge im
   Abschnitt [Libraries] ganz am Ende folgende Zeile hinzu:

      VideoMode.dll

   Beispiel:
      [Libraries]
      ReadFile.dll
      ...
      flmaterials.dll
      VideoMode.dll

3. Speichern und Freelancer wie gewohnt starten.

Hinweis: Füge VideoMode.dll NICHT in dacomsrv.ini (FLServer) ein — das Plugin
erkennt FLServer jedoch automatisch und bleibt dort sicher inaktiv.

--------------------------------------------------------------------------------
BEDIENUNG IM SPIEL
--------------------------------------------------------------------------------
Im Weltraum erscheint oben links ein kompakter "VIDEO"-Button:
  - Klick auf "VIDEO"          -> Videomodus sofort starten
  - Klick auf "Einstellungen"  -> Einstellungsfenster öffnen (verschiebbar an
                                  der Titelleiste "VIDEO")
  - F10                        -> VIDEO-Button ein- / ausblenden
  - F9                         -> Videomodus direkt starten / beenden
  - F11                        -> Screenshot speichern (auch über den Button "Screenshot")
  - Esc                        -> Videomodus beenden (ohne Pause-Menü)
  - Maus nach links oben       -> Blendet das goldene "X" zum Beenden ein

--------------------------------------------------------------------------------
FUNKTIONEN
--------------------------------------------------------------------------------
[Kamera]
  - Cockpit / Schiff ohne HUD : Blendet nur das HUD aus und behält die aktuelle
                                Cockpit- oder Außenansicht bei.
  - Kameramodus               : Pilot / Verfolgerkamera / NPC folgen /
                                Freie Kamera / Kamerafahrt (siehe unten)
                                (Für "NPC folgen" ein NPC-Schiff im Scanner
                                anvisieren; du fliegst dein Schiff weiter.)
  - Blickwinkel               : Von hinten / Von rechts / Von vorne / Von links
  - Distanz                   : 60 % – 300 %
  - Höhenwinkel               : -30° bis +70°
  - Umlauftempo               : Aus oder -24°/s bis +24°/s (automatischer Orbit)
  - Glättung                  : Normal / Sanft / Filmisch / Schnell / Aus
  - Schiffslichter            : An / Aus (schaltet Navigationslichter sauber ab)

[Freie Kamera und Kamerafahrt]
  Freie Kamera: Du fliegst die Kamera beim Filmen von Hand.
  Kamerafahrt : Du setzt einmal Punkte, die Kamera fliegt sie weich ab.
    1. Einstellungen > Kamera > Kameramodus "Kamerafahrt" > "Punkte setzen"
    2. Kamera an den Anfang fliegen, Enter. Weiterfliegen, wieder Enter usw.
    3. Esc, Dauer wählen, Videomodus starten. Am letzten Punkt endet das Video
       von selbst, auch die OBS-Aufnahme.
  Tasten      : WASD bewegen, E/Q hoch/runter, Maus umsehen, Mausrad Tempo,
                Umschalt schnell, Pfeil links/rechts neigen, Enter Punkt setzen,
                Rücktaste letzten Punkt entfernen
                (dein Schiff behält solange Kurs und Tempo)
  Befestigt an: "Weltraum" lässt die Fahrt, wo sie ist. Bei "Mein Schiff" fliegt
                die Kamera mit deinem Schiff mit, z. B. um es zu umrunden.
  Blick auf   : "Frei" = Richtung der Punkte, "Mein Schiff" = Schiff in der Mitte
  Vorschau    : spielt die Fahrt ohne Aufnahme ab
  Gespeichert : 9 Fahrten je Sternensystem und 9 fürs Schiff, in
                EXE\VideoMode_Paths.ini
  Im Multiplayer bleibt die Kamera höchstens 2 km vom eigenen Schiff entfernt.

[Audio]
  - Eigene Schiffsgeräusche   : An / Aus (stumm ohne Abbruch laufender Loops)
  - NPC-Funk                  : An / Aus (blendet Hintergrund-Funkverkehr aus)
  - Soundtrack                : Systemstandard oder beliebiger Track aus
                                DATA\AUDIO\music.ini (funktioniert auch mit Mods!)

[Aufnahme]
  - PNG-Screenshots ohne HUD, gespeichert unter SCREENSHOTS im Freelancer-Ordner
  - Mit OBS aufnehmen: startet und stoppt eine OBS-Aufnahme zusammen mit dem
    Videomodus (OBS 28 oder neuer: Werkzeuge > WebSocket-Servereinstellungen >
    WebSocket-Server aktivieren, dann das Passwort als ObsPassword in
    VideoMode.ini eintragen)

[Flug]  (aus Anti-Cheat-Gründen automatisch nur im Einzelspieler aktiv)
  - Reisetempo                : Auto oder 100 – 5.000 m/s
                                Während des Filmens live per Mausrad steuerbar:
                                Mausrad ±25 m/s · Umschalt ±1 · Strg ±250 m/s
  - Drehrate                  : 25 % – 150 %
  - Seitenschub / Vertikal    : 0 % – 100 %
  - NPC-Tarnung               : Verbirgt dich vor KI-Zielen
  - Geistermodus              : Kollisionen vorübergehend deaktivieren
  - Unverwundbar              : God-Mode (schützt Missions-Unverwundbarkeit)

--------------------------------------------------------------------------------
KONFIGURATION (EXE\VideoMode.ini)
--------------------------------------------------------------------------------
  - Language = en      (en = Englisch, de = Deutsch, auto = Windows-Sprache)
  - ShowButton = 1     (1 = VIDEO-Button beim Start zeigen, 0 = ausgeblendet)
  - PosX / PosY        (Panel-Position, wird beim Verschieben gespeichert)
  - UiScale = 0        (Fenstergröße, 0 = automatisch, oder z. B. 1.5)
  - ScreenshotKey / ScreenshotDir, ObsRecording / ObsHost / ObsPort / ObsPassword
  - ToggleButtonKey    (Standard: F10) / QuickStartKey (Standard: F9)

--------------------------------------------------------------------------------
DEINSTALLATION
--------------------------------------------------------------------------------
Entferne die Zeile "VideoMode.dll" aus EXE\dacom.ini und lösche VideoMode.dll
sowie VideoMode.ini und VideoMode_Paths.ini aus dem EXE-Ordner.
