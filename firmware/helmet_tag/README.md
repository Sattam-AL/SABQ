# Helmet Tag (Omar + Sattam)

Wiring: `hardware/wiring/SABQ_helmet_wiring.png` · Case: `hardware/helmet-tag/`

- Polls `GET /status/<ZONE_ID>` every 5 s → `level` + `alert_id`.
- Green solid = safe · yellow slow blink = caution · red fast blink + vibration = danger · blue blink = no connection.
- Voice: `/<LANG_FOLDER>/<alert_id>.mp3` on the DFPlayer SD card (copy `app/audio/0X` folders to the card root).
- Fall: free-fall < 0.4 g then impact > 2.5 g within 1 s → voice 005 + `POST /fall` → dashboard shows the worker.
- Serial demo commands (115200): `0 1 2 w f t`.

Libraries: DFRobotDFPlayerMini, ArduinoJson v7. Not yet compiled on hardware — send the first errors.
