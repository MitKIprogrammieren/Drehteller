# Drehteller

Drehteller für 3D-Scans mit ESP32-S3 Super Mini, ULN2003 und Schrittmotor 28BYJ-48. Bedienung im Browser unter http://drehteller.local.

| ESP32-S3 | ULN2003 |
|---|---|
| GPIO 4 | IN1 |
| GPIO 5 | IN2 |
| GPIO 6 | IN3 |
| GPIO 7 | IN4 |
| 5V | + |
| GND | − |

**Erstes Aufspielen:** `Drehteller-Webflasher.html` aus dem Branch `firmware` laden und in Chrome am Computer öffnen.

**WLAN einrichten:** Mit dem WLAN „Drehteller“ verbinden (Passwort `drehteller`), http://192.168.4.1 öffnen, unter „Einstellungen“ das Heim-WLAN eintragen.

**Updates:** Auf der Bedienseite unter „Einstellungen“ auf „Nach Updates suchen“ tippen.

**Neue Version veröffentlichen:** `VERSION` in `Drehteller_S3/Drehteller_S3.ino` um 1 erhöhen und nach `main` hochladen. GitHub übersetzt sie und legt sie im Branch `firmware` ab.
