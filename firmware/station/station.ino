// SABQ Site Station — ESP32 + DHT22 + buzzer + green/red LEDs
// Libraries: "DHT sensor library" (Adafruit), "ArduinoJson"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include "secrets.h"

#define DHT_PIN     4
#define BUZZER_PIN  25
#define LED_GREEN   26
#define LED_RED     27
#define DHT_TYPE    DHT22

DHT dht(DHT_PIN, DHT_TYPE);
const unsigned long PERIOD_MS = 60000;   // send every 60 s
unsigned long lastSend = 0;

// Local fallback: heat index (°C) -> level, so the station warns even without internet
int localLevel(float hiC) {
  if (hiC >= 41) return 2;   // high
  if (hiC >= 32) return 1;   // medium
  return 0;                  // low
}

void showLevel(int level) {
  digitalWrite(LED_GREEN, level == 0);
  digitalWrite(LED_RED,   level >= 1);
  if (level == 2) { tone(BUZZER_PIN, 2000, 400); }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_GREEN, OUTPUT); pinMode(LED_RED, OUTPUT); pinMode(BUZZER_PIN, OUTPUT);
  dht.begin();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("WiFi");
  for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) { delay(500); Serial.print("."); }
  Serial.println(WiFi.status() == WL_CONNECTED ? " connected" : " offline (local mode)");
}

void loop() {
  if (millis() - lastSend < PERIOD_MS && lastSend != 0) return;
  lastSend = millis();

  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (isnan(t) || isnan(h)) { Serial.println("DHT read failed"); return; }
  float hi = dht.computeHeatIndex(t, h, false);
  int level = localLevel(hi);
  showLevel(level);

  JsonDocument doc;
  doc["site_id"] = SITE_ID;
  doc["temp_c"] = t;
  doc["humidity"] = h;
  doc["heat_index_c"] = hi;
  doc["local_level"] = level;
  String body; serializeJson(doc, body);
  Serial.println(body);

  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(SERVER_URL);
    http.addHeader("Content-Type", "application/json");
    int code = http.POST(body);
    if (code > 0) {
      JsonDocument resp;   // server may answer {"level": 0|1|2}
      if (!deserializeJson(resp, http.getString()) && resp["level"].is<int>()) showLevel(resp["level"]);
    }
    Serial.printf("POST -> %d\n", code);
    http.end();
  }
}
