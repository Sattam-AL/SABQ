# Site Station

ESP32 + SHT31 + sound sensor + OLED 0.96" + LCD 1602 (I2C) + buzzer + LEDs (+ optional warning light).

- **OLED**: live temperature, humidity, noise, wind, current risk level and score. Shows `SENSOR FAULT!` instead of fake values if the SHT31 fails.
- **LCD 1602 — site bulletin**: rotates every 3 s → `Zone Z-B NOW` · `Forecast 14:00` · `15:00` · `16:00`. Forecast = Open-Meteo hourly temperature/wind sent through the AI model.
- Works **offline** (heat-index thresholds) when the API is unreachable; OLED shows `local`.

## Options (top of station.ino)
- `USE_DHT11 1` – DHT11 on GPIO4 until the SHT31 arrives (needs *DHT sensor library*).
- `USE_PIR 1` – PIR on GPIO32: movement during HIGH risk → 3 beeps, `KEEP OUT` on the LCD, `zone_entry` on the dashboard.
- `USE_LDR 1` – LDR AO on GPIO35: lighting % on the OLED.

## Wiring

| Part | ESP32 pin |
|---|---|
| SHT31 · OLED · LCD (I2C, shared) | SDA → GPIO 21, SCL → GPIO 22, VCC → 3.3V, GND |
| Sound sensor AO | GPIO 34 |
| Buzzer (+) | GPIO 25 |
| Green LED (+, 220Ω) | GPIO 26 |
| Red LED (+, 220Ω) | GPIO 27 |
| Relay IN (warning light, optional) | GPIO 33 |

I2C addresses: SHT31 `0x44`, OLED `0x3C`, LCD `0x27` (some LCD backpacks are `0x3F` — change in code if blank).
LCD 1602 backpacks usually need **5V** on VCC (use the ESP32 `VIN`/`5V` pin); its SDA/SCL still go to 21/22.

## Setup
1. Libraries: *Adafruit SHT31*, *Adafruit SSD1306*, *Adafruit GFX*, *LiquidCrystal I2C*, *ArduinoJson* (v7).
2. `secrets.example.h` → `the SETTINGS block at the top of station.ino`, fill WiFi, laptop IP, zone.
3. On the laptop: `cd ai && uvicorn app:app --host 0.0.0.0 --port 8000`, then configure the zone once:
   ```bash
   curl -X POST http://localhost:8000/zone -H "Content-Type: application/json" \
     -d '{"zone_id":"Z-B","work_type":"height","workers_count":12,"shift_hours":7}'
   ```
4. Board "ESP32 Dev Module", upload, open Serial Monitor at 115200.

## Calibrate before the demo
- **Noise**: compare with a phone sound-meter app; adjust `P2P_QUIET` / `P2P_LOUD` in `readNoiseDb()`.
- `vibration` is sent as 0 until the model is retrained with `noise_db`.

> Not yet compiled on hardware — report the first compile errors and they will be fixed.
