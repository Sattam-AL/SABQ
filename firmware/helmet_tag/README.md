# Helmet Tag (Omar + Sattam)

Wiring: `hardware/wiring/SABQ_helmet_wiring.png` · Case: `hardware/helmet-tag/`

- Polls `GET /status/<ZONE_ID>` every 5 s → `level` + `alert_id`.
- Green solid = safe · yellow slow blink = caution · red fast blink + vibration = danger · blue blink = no connection.
- Voice: `/<LANG_FOLDER>/<alert_id>.mp3` on the DFPlayer SD card (copy `app/audio/0X` folders to the card root).
- Fall: free-fall < 0.4 g then impact > 2.5 g within 1 s → voice 005 → worker has 10 s to tap the touch button (D33) to cancel → otherwise `POST /fall` → dashboard shows the worker.
- Touch during an alert → `POST /event` ack. Options: `USE_MOTOR` (0 = no vibration motor), `USE_TOUCH`.
- DFPlayer: falls back to no-ACK mode for black MP3-TF-16P clones.
- Touch button (TTP223, D33): tap within 10 s after a fall to cancel it (`fall_cancelled`), or tap during an alert to acknowledge (`ack`).
- `USE_MOTOR 0` = no vibration motor (colour + voice only). DFPlayer black clones are retried in no-ACK mode.
- Serial demo commands (115200): `0 1 2 w f k t`.

Libraries: DFRobotDFPlayerMini, ArduinoJson v7. Not yet compiled on hardware — send the first errors.
