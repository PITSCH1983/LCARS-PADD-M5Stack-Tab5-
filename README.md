# LCARS PADD

Eine Firmware für den **M5Stack Tab5** im Stil eines Star-Trek-PADD.
Sprachen: Deutsch, English, 日本語.

Idee und Projekt: **Pitsch83** (entstanden mit Hilfe von Claude, Anthropic)

| Home | Vollbild-Uhr |
| --- | --- |
| ![Home](home.png) | ![Uhr](uhr.png) |
| **Werkzeuge** | **Nachtmodus** |
| ![Werkzeuge](werkzeuge.png) | ![Nachtmodus](nacht.png) |

*Die Bilder sind am PC nachgestellt.*

## Funktionen

- Uhr, Wecker, Timer, Radio-Wecker, Einschlaf-Timer
- Internetradio (20 Plätze), MP3-Player, Audio-Spektrum
- Wetter, Tricorder, Energie-Anzeige, WLAN mit Sonar
- Roter Alarm, wählbare Töne, Erinnerungen, Meldungen vom Handy
- Nachtmodus, Netzwerk-Check, Status für Bambu-Lab-Drucker
- Dateimanager und Terminal

## Installation

Die ausführliche Anleitung steht in [LIESMICH.txt](LIESMICH.txt).
Kurz: Oben auf **Code → Download ZIP**, entpacken und den Ordner in
`LCARS_PADD_V1` umbenennen. `LCARS_PADD_V1.ino` in der Arduino IDE öffnen,
Passwörter ändern und auf das Tab5 hochladen.

## Zusatzprojekt: Türklingel

Ein D1 mini meldet das Klingeln an das PADD:
[Anleitung und Verdrahtung](extras/Klingel_PADD/KLINGEL.txt).

![Verdrahtung](extras/Klingel_PADD/verdrahtung.png)

## Lizenz und Hinweis

GPL-3.0, siehe [LICENSE](LICENSE). Ohne jede Gewährleistung.

Privates Fan-Projekt ohne Verbindung zu den Rechteinhabern von Star Trek.
Namen und Look gehören ihren Inhabern. Töne und Schriften sind nicht enthalten.
