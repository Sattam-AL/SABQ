// SABQ Site Station — ESP32
// Sensors : SHT31 (temperature + humidity), analog sound sensor (approx. noise dB)
// Displays: OLED 0.96" SSD1306 (live readings) + LCD 1602 I2C (risk bulletin, next 3 hours)
// Alerts  : buzzer, green/red LEDs, optional warning light via relay
// Cloud   : POST /reading to the SABQ API (ai/app.py) — wind + forecast from Open-Meteo
//
// Libraries (Arduino Library Manager):
//   Adafruit SHT31 Library, Adafruit SSD1306, Adafruit GFX Library,
//   LiquidCrystal I2C (Frank de Brabander), ArduinoJson (v7)
// Board: "ESP32 Dev Module"
// Current wiring: DHT11 D4, OLED+LCD on SDA21/SCL22, LEDs green D14 / yellow D26 / red D27

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Wire.h>
#include <time.h>
#include <ArduinoJson.h>
#include <Adafruit_SHT31.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LiquidCrystal_I2C.h>
#include "secrets.h"   // WIFI_SSID, WIFI_PASSWORD, API_BASE, ZONE_ID, SITE_LAT, SITE_LON

// ---------- options (1 = on, 0 = off) ----------
#define USE_DHT11  1   // 1 = DHT11 on GPIO4 (until the SHT31 arrives), 0 = SHT31 on I2C
#define USE_PIR    0   // 1 = PIR motion sensor on GPIO32: alarm when someone enters the zone during HIGH risk
#define USE_LDR    0   // 1 = light sensor (LDR module) on GPIO35: lighting % on OLED + sent to the AI (dark raises risk)
#define USE_JOY    0   // 1 = joystick demo mode: press to toggle DEMO, push up/down to raise/lower temperature
#define USE_SOUND  0   // 1 = sound sensor AO on GPIO34 (0 while the sensor reads 4095 / not fixed)
#define USE_BUZZER 0   // 1 = buzzer on GPIO25 (TMB12A05 is a 5V active buzzer: needs the S8050 transistor)
#if USE_DHT11
  #include <DHT.h>     // "DHT sensor library" by Adafruit
#endif

// ---------- pins ----------
#define PIN_SOUND   34   // sound sensor AO (input-only pin)
#define PIN_BUZZER  25
#define PIN_LED_G   14   // green  = LOW
#define PIN_LED_Y   26   // yellow = MEDIUM or HIGH
#define PIN_LED_R   27   // red    = HIGH (optional)
#define PIN_RELAY   33   // optional warning light
#define PIN_DHT     4    // DHT11 S pin (if USE_DHT11)
#define PIN_PIR     32   // PIR OUT (if USE_PIR)
#define PIN_LDR     35   // LDR S/AO (if USE_LDR, input-only pin)
#define PIN_JOY_Y   39   // joystick VRy (VN pin, input-only) - joystick +5V pin goes to 3.3V!
#define PIN_JOY_SW  13   // joystick SW
// I2C: SDA 21, SCL 22 (shared by SHT31 0x44, OLED 0x3C, LCD 0x27)

// ---------- timing ----------
const unsigned long READ_MS     = 5000;     // sensors + OLED
const unsigned long SEND_MS     = 60000;    // POST /reading
const unsigned long WEATHER_MS  = 900000;   // Open-Meteo every 15 min
const unsigned long LCD_PAGE_MS = 3000;     // bulletin page rotation

Adafruit_SHT31 sht;
#if USE_DHT11
DHT dht(PIN_DHT, DHT11);
#endif
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
LiquidCrystal_I2C* lcdp = nullptr;   // address found at start (0x27 or 0x3F)
#define lcd (*lcdp)

float tempC = NAN, hum = NAN, noiseDb = 0, windKmh = 0;
float fcTemp[3] = {NAN, NAN, NAN}, fcWind[3] = {0, 0, 0};
int   fcHour[3] = {-1, -1, -1};
int   level = -1;            // -1 unknown, 0 low, 1 medium, 2 high
float score = NAN;
String fcLevel[3] = {"-", "-", "-"};
bool  sensorOk = false, online = false;
int   lightPct = -1;                 // LDR, -1 = not used
unsigned long lastIntrusion = 0;     // PIR cooldown
bool  demo = false;                  // joystick demo mode
float demoOffset = 0;                // added to the real temperature in demo mode
unsigned long tRead = 0, tSend = 0, tWeather = 0, tLcd = 0;
int lcdPage = 0;

// ---------------------------------------------------------------- helpers
int localHour() {
  struct tm t;
  if (getLocalTime(&t, 50)) return t.tm_hour;
  return 12;
}

// Temperature + humidity from SHT31 or DHT11
bool readTH(float& t, float& h) {
#if USE_DHT11
  t = dht.readTemperature(); h = dht.readHumidity();
#else
  t = sht.readTemperature(); h = sht.readHumidity();
#endif
  return !isnan(t) && !isnan(h);
}

// Approximate sound level: peak-to-peak over 50 ms mapped to 40..110 dB.
// Calibrate MIN/MAX against a phone sound-meter app before the demo.
float readNoiseDb() {
  if (!USE_SOUND) return 0;
  const int P2P_QUIET = 20, P2P_LOUD = 2500;
  int lo = 4095, hi = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < 50) { int v = analogRead(PIN_SOUND); lo = min(lo, v); hi = max(hi, v); }
  float p2p = max(1, hi - lo);
  float db = 40.0 + 70.0 * (log10(p2p) - log10(P2P_QUIET)) / (log10(P2P_LOUD) - log10(P2P_QUIET));
  return constrain(db, 40.0, 110.0);
}

// Local fallback (same thresholds idea as the model): heat index -> level
int localLevel(float t, float h) {
  if (isnan(t)) return -1;
  float T = t * 9 / 5 + 32, R = h;   // NOAA heat index (°F)
  float HI = -42.379 + 2.04901523*T + 10.14333127*R - .22475541*T*R - .00683783*T*T - .05481717*R*R
             + .00122874*T*T*R + .00085282*T*R*R - .00000199*T*T*R*R;
  if (T < 80) HI = T;
  float hiCel = (HI - 32) * 5 / 9;
  if (hiCel >= 41) return 2;
  if (hiCel >= 32) return 1;
  return 0;
}

void showLevel(int lv) {
  digitalWrite(PIN_LED_G, lv == 0);
  digitalWrite(PIN_LED_Y, lv >= 1);
  digitalWrite(PIN_LED_R, lv == 2);
  if (USE_BUZZER && lv == 2) { digitalWrite(PIN_BUZZER, HIGH); delay(300); digitalWrite(PIN_BUZZER, LOW); }
}
void beep(int ms) { if (USE_BUZZER) { digitalWrite(PIN_BUZZER, HIGH); delay(ms); digitalWrite(PIN_BUZZER, LOW); } }

const char* levelName(int lv) { return lv == 2 ? "HIGH" : lv == 1 ? "MEDIUM" : lv == 0 ? "LOW" : "--"; }

// ---------------------------------------------------------------- network
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) delay(250);
  if (WiFi.status() == WL_CONNECTED) configTime(3 * 3600, 0, "pool.ntp.org");   // Riyadh UTC+3
}

// Wind now + temperature/wind for the next 3 hours (no API key needed)
void fetchWeather() {
  if (WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure cli; cli.setInsecure();
  HTTPClient http;
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + SITE_LAT + "&longitude=" + SITE_LON +
               "&current=wind_speed_10m&hourly=temperature_2m,wind_speed_10m&forecast_hours=4&timezone=Asia%2FRiyadh";
  if (!http.begin(cli, url)) return;
  if (http.GET() == 200) {
    JsonDocument d;
    if (!deserializeJson(d, http.getString())) {
      windKmh = d["current"]["wind_speed_10m"] | windKmh;
      for (int i = 0; i < 3; i++) {
        const char* ts = d["hourly"]["time"][i + 1];           // "2026-11-05T14:00"
        fcHour[i] = ts ? atoi(ts + 11) : -1;
        fcTemp[i] = d["hourly"]["temperature_2m"][i + 1] | NAN;
        fcWind[i] = d["hourly"]["wind_speed_10m"][i + 1] | 0.0;
      }
    }
  }
  http.end();
}

// POST /reading -> {"level":0|1|2,"risk_level":"high","risk_score":71.3}
bool postReading(int hour, float t, float h, float wind, int& outLevel, float& outScore, String& outName, bool forecast) {
  if (WiFi.status() != WL_CONNECTED || isnan(t)) return false;
  HTTPClient http;
  http.begin(String(API_BASE) + "/reading");
  http.addHeader("Content-Type", "application/json");
  JsonDocument doc;
  doc["zone_id"]     = ZONE_ID;
  doc["hour"]        = hour;
  doc["temperature"] = t;
  doc["humidity"]    = h;
  doc["vibration"]   = 0;          // TODO: replaced by noise_db once the model is retrained
  doc["noise_db"]    = noiseDb;    // ignored by the API until then
  doc["wind_speed"]  = wind;
  doc["forecast"]    = forecast;   // forecast hours are not stored as the live zone status
  if (lightPct >= 0 && !forecast) doc["light"] = lightPct;
  String body; serializeJson(doc, body);
  int code = http.POST(body);
  bool ok = false;
  if (code == 200) {
    JsonDocument r;
    if (!deserializeJson(r, http.getString())) {
      outLevel = r["level"] | -1;
      outScore = r["risk_score"] | NAN;
      outName  = String((const char*)(r["risk_level"] | "--"));
      ok = outLevel >= 0;
    }
  } else {
    Serial.printf("POST /reading -> %d (configure the zone with POST /zone first)\n", code);
  }
  http.end();
  return ok;
}

// Station events (e.g. someone entered the zone during HIGH risk) -> engineer dashboard
void postEvent(const char* type) {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  http.begin(String(API_BASE) + "/event");
  http.addHeader("Content-Type", "application/json");
  String body = String("{\"worker_id\":\"STATION\",\"zone_id\":\"") + ZONE_ID + "\",\"type\":\"" + type + "\"}";
  Serial.printf("POST /event %s -> %d\n", type, http.POST(body));
  http.end();
}

// ---------------------------------------------------------------- displays
void drawOled() {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1); oled.setCursor(0, 0);
  oled.printf("SABQ %s %s%s", ZONE_ID, online ? "online" : "local", demo ? " DEMO" : "");
  if (!sensorOk) {
    oled.setTextSize(2); oled.setCursor(0, 24); oled.print("SENSOR");
    oled.setCursor(0, 44); oled.print("FAULT!");
    oled.display(); return;
  }
  oled.setTextSize(2); oled.setCursor(0, 14); oled.printf("%.1fC", tempC);
  oled.setTextSize(1); oled.setCursor(84, 14); oled.printf("%.0f%%", hum);
  oled.setCursor(84, 24); oled.printf("%.0fdB", noiseDb);
  oled.setCursor(0, 34); oled.printf("Wind %.0f km/h", windKmh);
  if (lightPct >= 0) { oled.setCursor(84, 34); oled.printf("L%d%%", lightPct); }
  oled.setTextSize(2); oled.setCursor(0, 46);
  if (!isnan(score)) oled.printf("%s %.0f", levelName(level), score); else oled.print(levelName(level));
  oled.display();
}

void drawLcd() {
  lcd.clear();
  if (lcdPage == 0) {
    lcd.setCursor(0, 0); lcd.printf("Zone %s NOW", ZONE_ID);
    lcd.setCursor(0, 1); lcd.printf("%-6s %.0fC", levelName(level), tempC);
    if (lightPct >= 0 && lightPct < 20) { lcd.setCursor(11, 0); lcd.print("DARK"); }
  } else {
    int i = lcdPage - 1;
    lcd.setCursor(0, 0); lcd.printf("Forecast %02d:00", fcHour[i] < 0 ? 0 : fcHour[i]);
    lcd.setCursor(0, 1);
    if (isnan(fcTemp[i])) lcd.print("no forecast");
    else lcd.printf("%-6s %.0fC", fcLevel[i].c_str(), fcTemp[i]);
  }
  lcdPage = (lcdPage + 1) % 4;   // NOW, +1h, +2h, +3h
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT); pinMode(PIN_LED_G, OUTPUT); pinMode(PIN_LED_Y, OUTPUT); pinMode(PIN_LED_R, OUTPUT);
  Wire.begin(21, 22);
  uint8_t la = 0x27; Wire.beginTransmission(0x27); if (Wire.endTransmission() != 0) la = 0x3F;
  lcdp = new LiquidCrystal_I2C(la, 16, 2);
  int leds[] = {PIN_LED_G, PIN_LED_Y, PIN_LED_R};
  for (int i = 0; i < 3; i++) { digitalWrite(leds[i], HIGH); delay(250); digitalWrite(leds[i], LOW); }   // LED self-test
#if USE_DHT11
  dht.begin(); delay(1500);
  float t0, h0; sensorOk = readTH(t0, h0);
#else
  sensorOk = sht.begin(0x44);
#endif
#if USE_PIR
  pinMode(PIN_PIR, INPUT_PULLDOWN);
#endif
#if USE_JOY
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
#endif
  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) Serial.println("OLED not found");
  lcd.init(); lcd.backlight();
  lcd.setCursor(0, 0); lcd.print("SABQ starting..");
  oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(2); oled.setCursor(0, 20); oled.print("SABQ"); oled.display();
  connectWiFi();
  fetchWeather();
}

void loop() {
  unsigned long now = millis();

  if (now - tRead >= READ_MS || tRead == 0) {
    tRead = now;
    float t, h;
    sensorOk = readTH(t, h);
#if USE_JOY
    if (demo) {
      int y = analogRead(PIN_JOY_Y);                 // centre ~1900
      if (y < 800)  demoOffset += 2.0;               // push up   -> hotter
      if (y > 3200) demoOffset -= 2.0;               // push down -> cooler
      demoOffset = constrain(demoOffset, -10, 25);
      t += demoOffset;
    }
#endif
    if (sensorOk) { tempC = t; hum = h; }
    else beep(150);          // fault beep — never pretend a value
    noiseDb = readNoiseDb();
#if USE_LDR
    lightPct = map(analogRead(PIN_LDR), 0, 4095, 100, 0);   // module AO is high in the dark; flip if reversed
#endif
    if (!online) { level = localLevel(tempC, hum); score = NAN; showLevel(level); }
    drawOled();
  }

  if (now - tWeather >= WEATHER_MS) { tWeather = now; connectWiFi(); fetchWeather(); }

#if USE_JOY
  static bool lastSw = HIGH;
  bool sw = digitalRead(PIN_JOY_SW);
  if (lastSw == HIGH && sw == LOW) {               // press -> toggle demo mode
    demo = !demo; demoOffset = 0; tSend = 0;
    beep(120);
    Serial.printf("DEMO mode %s\n", demo ? "ON" : "OFF");
  }
  lastSw = sw;
#endif

  if ((now - tSend >= (demo ? 10000UL : SEND_MS) || tSend == 0) && sensorOk) {
    tSend = now;
    connectWiFi();
    int lv; float sc; String nm;
    online = postReading(localHour(), tempC, hum, windKmh, lv, sc, nm, false);
    if (online) {
      level = lv; score = sc; showLevel(level);
      for (int i = 0; i < 3; i++) {             // model forecast for the next 3 hours
        int flv; float fsc; String fnm;
        if (fcHour[i] >= 0 && !isnan(fcTemp[i]) && postReading(fcHour[i], fcTemp[i], hum, fcWind[i], flv, fsc, fnm, true))
          fcLevel[i] = levelName(flv);
      }
    }
    Serial.printf("T=%.1f H=%.0f N=%.0fdB W=%.0f -> %s %.1f (%s)\n", tempC, hum, noiseDb, windKmh, levelName(level), score, online ? "API" : "local");
    drawOled();
  }

  if (now - tLcd >= LCD_PAGE_MS) { tLcd = now; drawLcd(); }

#if USE_PIR
  // Restricted zone: movement detected while the zone is HIGH risk
  if (level == 2 && digitalRead(PIN_PIR) == HIGH && now - lastIntrusion > 30000) {
    lastIntrusion = now;
    for (int i = 0; i < 3; i++) { beep(150); delay(100); }
    lcd.clear(); lcd.setCursor(0, 0); lcd.print("!! KEEP OUT !!"); lcd.setCursor(0, 1); lcd.print("HIGH RISK ZONE");
    postEvent("zone_entry");
  }
#endif
}
