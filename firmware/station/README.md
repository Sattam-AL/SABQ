# Site Station (Sattam + Omar)

ESP32 + DHT22 + buzzer + green/red LEDs. Sends a reading every 60 s and warns locally even without internet.

| Part | ESP32 pin |
|---|---|
| DHT22 data | GPIO 4 (+ 10k pull-up to 3.3V if the module has none) |
| Buzzer (+) | GPIO 25 |
| Green LED (+, 220Ω) | GPIO 26 |
| Red LED (+, 220Ω) | GPIO 27 |

Setup: copy `secrets.example.h` → `secrets.h`, fill WiFi + server URL, install libraries *DHT sensor library* and *ArduinoJson* (v7), upload with board "ESP32 Dev Module".

Local thresholds use heat index (°C): <32 low · 32–41 medium · ≥41 high (adjust with Layan's weights).
