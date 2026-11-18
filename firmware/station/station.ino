// =====================================================================
//  SABQ (سَبْق) — Site Station  ·  ESP32 DevKit V1
//  Works OFFLINE by itself, and ONLINE with the SABQ API + live website:
//    - sends readings every 5 s  -> POST /reading   (AI risk level comes back)
//    - reads remote control      -> GET  /command/<zone>  (demo, temperature, relay, LCD message)
//    - reports danger-zone entry -> POST /event
//
//  Wiring (tested):
//    DHT11 out -> D4            OLED + LCD : SDA D21, SCL D22
//    Sound AO  -> D34           IR obstacle OUT -> D35
//    Joystick VRy -> VN (D39), SW -> D13   (joystick +5V pin goes to 3.3V!)
//    PIR OUT   -> D32           Relay IN -> D33
//    LEDs: green D14, yellow D26, red D27 (each with 220 ohm)
//    3.3V rail (top): DHT11, OLED, sound, IR, joystick
//    5V rail (bottom, VIN): LCD, PIR, relay
//
//  Libraries: DHT sensor library, Adafruit SSD1306, Adafruit GFX,
//             LiquidCrystal I2C, ArduinoJson (v7)
//  Board: "ESP32 Dev Module", Upload speed 115200
// =====================================================================

#include <WiFi.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <time.h>
#include <DHT.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LiquidCrystal_I2C.h>

// ------------------- SETTINGS (edit these) -------------------
#define USE_WIFI      1                          // 0 = offline only
const char* WIFI_SSID     = "your-wifi";         // 2.4 GHz Wi-Fi or phone hotspot
const char* WIFI_PASSWORD = "your-password";
const char* API_BASE      = "http://192.168.1.10:8000";   // address printed by start_sabq.bat
const char* ZONE_ID       = "Z-A";               // Z-A / Z-B / Z-C
// -------------------------------------------------------------

#define PIN_DHT     4
#define PIN_SOUND   34
#define PIN_IR      35
#define PIN_JOY_Y   39
#define PIN_JOY_SW  13
#define PIN_PIR     32
#define USE_PIR     1      // 1 = PIR motion sensor in use (aim it at the crane zone); 0 = ignore it, IR alone triggers KEEP OUT
#define PIN_RELAY   33
#define LED_GREEN   14
#define LED_YELLOW  26
#define LED_RED     27
#define PIN_BUZZER  25     // 5V active buzzer through an S8050 transistor (1k to the base)
#define USE_BUZZER  0      // 1 = 5V buzzer wired on D25 via S8050; 0 = no buzzer

DHT dht(PIN_DHT, DHT11);
Adafruit_SSD1306 oled(128, 64, &Wire, -1, 100000, 100000);   // slow I2C = stable with many wires
LiquidCrystal_I2C* lcd = nullptr;
bool hasOled = false;

// live values
float tempC = NAN, hum = NAN, heatIdx = NAN;
int   sound = 0, quietSound = 0, level = 0;
bool  loud = false, nearBy = false, motion = false, alarmOn = false;
bool  online = false, wifiOk = false;
int   apiLevel = -1;
float apiScore = NAN;

// control (joystick or website)
bool  demo = false;
float demoOffset = 0;
String relayMode = "auto";     // auto / on / off
int   manualLevel = -1;        // risk level forced on the website (-1 = sensors + AI decide)
String lcdMessage = "";
long  lastSeq = -1;

unsigned long tRead = 0, tSend = 0, tCmd = 0, tLastEvent = 0, tBuzzLast = 0;
const char* NAMES[] = {"LOW", "MEDIUM", "HIGH"};

// ------------------------------------------------------------- helpers
bool ping(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

int readSound() {
  int lo = 4095, hi = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < 50) {
    int v = analogRead(PIN_SOUND);
    lo = min(lo, v); hi = max(hi, v);
  }
  return hi - lo;
}

int localHour() {
  struct tm t;
  if (getLocalTime(&t, 50)) return t.tm_hour;
  return 12;
}

int heatLevel(float hiC) {
  if (hiC >= 40) return 2;
  if (hiC >= 32) return 1;
  return 0;
}

// ------------------------------------------------------------- network
void connectWiFi() {
#if USE_WIFI
  if (WiFi.status() == WL_CONNECTED) { wifiOk = true; return; }
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // lower Wi-Fi peak current: stops brownout resets on a power bank
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) delay(250);
  wifiOk = WiFi.status() == WL_CONNECTED;
  if (wifiOk) {
    configTime(3 * 3600, 0, "pool.ntp.org");     // Riyadh UTC+3
    Serial.print("WiFi OK, IP "); Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi not connected (working offline)");
  }
#endif
}

bool postReading() {
#if USE_WIFI
  if (WiFi.status() != WL_CONNECTED || isnan(tempC)) return false;
  HTTPClient http;
  http.setConnectTimeout(1500); http.setTimeout(1500);
  http.begin(String(API_BASE) + "/reading");
  http.addHeader("Content-Type", "application/json");
  JsonDocument d;
  d["zone_id"] = ZONE_ID;      d["hour"] = localHour();
  d["temperature"] = tempC;    d["humidity"] = hum;
  d["vibration"] = 0;          d["wind_speed"] = 10;
  d["noise"] = sound;          d["loud"] = loud;
  d["near"] = nearBy;          d["motion"] = motion;
  d["demo"] = demo;            d["local_level"] = level;
  String body; serializeJson(d, body);
  int code = http.POST(body);
  bool ok = false;
  if (code == 200) {
    JsonDocument r;
    if (!deserializeJson(r, http.getString())) {
      apiLevel = r["level"] | -1;
      apiScore = r["risk_score"] | NAN;
      ok = apiLevel >= 0;
    }
  } else {
    Serial.printf("POST /reading -> %d\n", code);
  }
  http.end();
  return ok;
#else
  return false;
#endif
}

void getCommand() {
#if USE_WIFI
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  http.setConnectTimeout(1500); http.setTimeout(1500);
  http.begin(String(API_BASE) + "/command/" + ZONE_ID);
  if (http.GET() == 200) {
    JsonDocument c;
    if (!deserializeJson(c, http.getString())) {
      long seq = c["seq"] | 0;
      if (seq != lastSeq) {                      // only apply NEW website commands
        if (lastSeq >= 0 || seq > 0) {
          demo       = c["demo"] | demo;
          demoOffset = c["offset"] | demoOffset;
          relayMode  = String((const char*)(c["relay"] | "auto"));
          lcdMessage = String((const char*)(c["message"] | ""));
          manualLevel = c["level"].isNull() ? -1 : (int)c["level"];
          Serial.printf("WEB CMD #%ld demo=%d offset=%.1f relay=%s level=%d msg=%s\n",
                        seq, demo, demoOffset, relayMode.c_str(), manualLevel, lcdMessage.c_str());
        }
        lastSeq = seq;
      }
    }
  }
  http.end();
#endif
}

void postEvent(const char* type) {
#if USE_WIFI
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  http.setConnectTimeout(1500); http.setTimeout(1500);
  http.begin(String(API_BASE) + "/event");
  http.addHeader("Content-Type", "application/json");
  String body = String("{\"worker_id\":\"STATION\",\"zone_id\":\"") + ZONE_ID + "\",\"type\":\"" + type + "\"}";
  Serial.printf("POST /event %s -> %d\n", type, http.POST(body));
  http.end();
#endif
}

// ------------------------------------------------------------- displays
void drawOled() {
  if (!hasOled) return;
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1); oled.setCursor(0, 0);
  oled.printf("SABQ %s %s%s", ZONE_ID, online ? "ONLINE" : "local", demo ? " DEMO" : "");
  oled.setTextSize(2); oled.setCursor(0, 14);
  oled.printf("%.1fC", tempC);
  oled.setTextSize(1); oled.setCursor(84, 14); oled.printf("%.0f%%", hum);
  oled.setCursor(84, 24); oled.printf("HI%.0f", heatIdx);
  oled.setCursor(0, 36);
  oled.printf("%s%s%s", loud ? "NOISE " : "", nearBy ? "NEAR " : "", motion ? "MOVE" : "");
  oled.setTextSize(2); oled.setCursor(0, 48);
  if (alarmOn) oled.print("KEEP OUT");
  else if (!isnan(apiScore) && online) oled.printf("%s %.0f", NAMES[level], apiScore);
  else oled.print(NAMES[level]);
  oled.display();
}

void drawLcd() {
  if (!lcd) return;
  lcd->setCursor(0, 0);
  if (alarmOn)                 lcd->print("!! KEEP OUT !!  ");
  else if (lcdMessage.length()) lcd->printf("%-16s", lcdMessage.substring(0, 16).c_str());
  else                         lcd->printf("T%.1f H%.0f%% %-5s", tempC, hum, loud ? "NOISE" : "");
  lcd->setCursor(0, 1);
  lcd->printf("RISK:%-6s %s%s ", NAMES[level], online ? "W" : "-", demo ? "D" : " ");
}

// ------------------------------------------------------------- setup
void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);   // Wi-Fi start-up dips the 3.3 V with LCD + relay on the board; keep running
  Serial.begin(115200); delay(500);
  pinMode(LED_GREEN, OUTPUT); pinMode(LED_YELLOW, OUTPUT); pinMode(LED_RED, OUTPUT);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT); digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
  pinMode(PIN_PIR, INPUT_PULLDOWN);
  Wire.begin(21, 22); Wire.setClock(100000);
  dht.begin(); delay(200);

  hasOled = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  uint8_t addr = ping(0x27) ? 0x27 : (ping(0x3F) ? 0x3F : 0);
  if (addr) { lcd = new LiquidCrystal_I2C(addr, 16, 2); lcd->init(); lcd->backlight(); }
  Serial.printf("OLED %s, LCD %s\n", hasOled ? "OK" : "NO", addr ? "OK" : "NO");

  if (lcd) { lcd->setCursor(0, 0); lcd->print("SABQ Station"); lcd->setCursor(0, 1); lcd->print("Quiet please..."); }
  if (hasOled) { oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(2);
                 oled.setCursor(20, 10); oled.print("SABQ"); oled.setTextSize(1);
                 oled.setCursor(10, 45); oled.print("Calibrating..."); oled.display(); }

  int leds[] = {LED_GREEN, LED_YELLOW, LED_RED};                 // LED self-test
  for (int i = 0; i < 3; i++) { digitalWrite(leds[i], HIGH); delay(300); digitalWrite(leds[i], LOW); }
  if (USE_BUZZER) { digitalWrite(PIN_BUZZER, HIGH); delay(120); digitalWrite(PIN_BUZZER, LOW); }   // buzzer self-test
  delay(300);

  long sum = 0;                                                 // sound calibration (3 s quiet)
  for (int i = 0; i < 40; i++) sum += readSound();
  quietSound = sum / 40;
  Serial.printf("Quiet sound level = %d\n", quietSound);

  if (lcd) { lcd->setCursor(0, 1); lcd->print("Connecting WiFi "); }
  connectWiFi();
}

// ------------------------------------------------------------- loop
void loop() {
  unsigned long now = millis();

  // joystick button: demo on/off (local control)
  static bool lastSw = HIGH;
  static unsigned long tPress = 0;
  bool sw = digitalRead(PIN_JOY_SW);
  if (lastSw == HIGH && sw == LOW && millis() - tPress > 1000) {   // debounce
    tPress = millis();
    demo = !demo; demoOffset = 0;
    Serial.println(demo ? "DEMO ON (joystick)" : "DEMO OFF (joystick)");
  }
  lastSw = sw;

  if (now - tRead >= 500) {
    tRead = now;

    // joystick up/down changes the demo temperature
    if (demo) {
      int y = analogRead(PIN_JOY_Y);
      if (y < 1300) demoOffset += 1.0;
      if (y > 2500) demoOffset -= 1.0;
      demoOffset = constrain(demoOffset, -10, 25);
    }

    float t = dht.readTemperature(), h = dht.readHumidity();
    // keep the last good reading; if the DHT11 never answers (loose wire), fall back to
    // 28 C / 40 % after 10 s so the station, website and helmet keep working in the demo
    static float baseT = NAN, baseH = NAN;
    static bool warned = false;
    if (!isnan(t) && !isnan(h)) { baseT = t; baseH = h; }
    else if (isnan(baseT) && now > 10000) {
      baseT = 28; baseH = 40;
      if (!warned) { warned = true; Serial.println("DHT11 not reading -> using 28C so the demo keeps running"); }
    }
    if (isnan(baseT)) { Serial.println("DHT11 read failed"); return; }
    tempC = baseT + (demo ? demoOffset : 0); hum = baseH;

    sound  = readSound();
    // loud only if clearly above the quiet level for ~1.5 s in a row (a noisy mic module no longer
    // flips the zone to MEDIUM on its own); ignore our own buzzer
    static int loudCount = 0;
    bool over = sound > quietSound + max(400, quietSound / 2) && now - tBuzzLast > 400;
    loudCount = over ? min(loudCount + 1, 10) : 0;
    loud = loudCount >= 3;
    nearBy = analogRead(PIN_IR) < 1000;
    motion = USE_PIR && digitalRead(PIN_PIR) == HIGH;
    heatIdx = dht.computeHeatIndex(tempC, hum, false);

    // final level = the higher of the AI level and the heat rule, then +1 for noise
    level = heatLevel(heatIdx);
    if (online && apiLevel > level) level = apiLevel;
    if (loud && level < 2) level++;
    if (manualLevel >= 0 && manualLevel <= 2) level = manualLevel;   // engineer forced the level on the website

    alarmOn = level == 2 && (nearBy || motion);
    if (alarmOn && now - tLastEvent > 30000) { tLastEvent = now; postEvent("zone_entry"); }

    digitalWrite(LED_GREEN,  level == 0);
    digitalWrite(LED_YELLOW, level == 1);
    digitalWrite(LED_RED,    level == 2);
    bool relay = relayMode == "on" ? true : relayMode == "off" ? false : alarmOn;
    digitalWrite(PIN_RELAY, relay);

    drawOled();
    drawLcd();
    Serial.printf("T=%.1f H=%.0f HI=%.1f SND=%d %s%s%s RISK=%s %s%s\n",
                  tempC, hum, heatIdx, sound, loud ? "LOUD " : "", nearBy ? "NEAR " : "",
                  motion ? "MOTION " : "", NAMES[level], online ? "[WEB]" : "[local]", demo ? " DEMO" : "");
  }

  // buzzer: KEEP OUT = fast beeps, HIGH risk = one short beep every 2 s, otherwise silent
  if (USE_BUZZER) {
    bool on = false;
    if (alarmOn)         on = (now / 150) % 2;
    else if (level == 2) on = (now % 2000) < 150;
    digitalWrite(PIN_BUZZER, on);
    if (on) tBuzzLast = now;
  }

#if USE_WIFI
  if (now - tSend >= 5000) { tSend = now; online = postReading(); }
  if (online && now - tCmd >= 2000) { tCmd = now; getCommand(); }
  if (WiFi.status() != WL_CONNECTED) { wifiOk = false; online = false; }   // ESP32 reconnects by itself
  else if (!wifiOk) { wifiOk = true; configTime(3 * 3600, 0, "pool.ntp.org"); Serial.println("WiFi back"); }
#endif
}
