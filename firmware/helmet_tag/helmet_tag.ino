// SABQ Helmet Tag — ESP32
// Reads the live risk of its zone from the API and alerts the worker with:
//   colour + blink pattern (works for colour-blind users), vibration, and voice in his language.
// Detects falls with the MPU6050 and reports them to the engineer (POST /fall).
// Touch button (TTP223): tap within 10 s to cancel a false fall, or tap to confirm a danger alert was seen.
// Vibration motor is optional (USE_MOTOR) - without it the tag alerts with colour + voice.
//
// Libraries: DFRobotDFPlayerMini, ArduinoJson (v7). MPU6050 is read directly (no library).
// Board: "ESP32 Dev Module"
// Demo without WiFi: type in Serial Monitor (115200):  0 / 1 / 2 = level,  f = fall,  k = touch,  t = test all

#include <WiFi.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include <HTTPClient.h>
#include <Wire.h>
#include <ArduinoJson.h>
#include <DFRobotDFPlayerMini.h>
#include "secrets.h"

// ---------- pins (see hardware/wiring/SABQ_helmet_wiring.png) ----------
#define PIN_R      25
#define PIN_G      26
#define PIN_B      27
#define PIN_MOTOR  32     // via S8050 + 1k
#define DF_RX      16     // ESP32 RX2  <- DFPlayer TX
#define DF_TX      17     // ESP32 TX2  -> DFPlayer RX (through 1k)
uint8_t MPU_ADDR = 0x68;   // auto-detected: 0x68/0x69 MPU6050, 0x18/0x19 LIS3DH-type accelerometer
bool isLis = false;
#define PIN_TOUCH  33     // TTP223 SIG

#define USE_MOTOR  0      // 1 = vibration motor wired (S8050 + diode), 0 = colour + voice only
#define USE_TOUCH  1      // 1 = touch button wired
#define SD_FOLDERS 1      // 1 = SD card has folders 01..06 (copy app/audio/*), 0 = loose files played by order

const unsigned long FALL_CANCEL_MS = 10000;   // time the worker has to tap "I'm OK"

const unsigned long POLL_MS = 5000;

HardwareSerial dfSerial(2);
DFRobotDFPlayerMini df;
bool hasDf = false, hasMpu = false, online = false, useRoot = false;   // useRoot: SD has no language folder -> play files by order
int level = -1;                 // -1 unknown, 0 safe, 1 caution, 2 danger
String alertId = "001";
int    langFolder = LANG_FOLDER;   // can be changed live from the website (site.html)
String zone = ZONE_ID;             // can be re-assigned from the website
unsigned long tPoll = 0, tBlink = 0, fallUntil = 0, fallPendingAt = 0;
bool blinkOn = false, acked = false;

// ---------------------------------------------------------------- outputs
void rgb(bool r, bool g, bool b) { digitalWrite(PIN_R, r); digitalWrite(PIN_G, g); digitalWrite(PIN_B, b); }

void vibrate(int pulses, int onMs) {
  if (!USE_MOTOR) return;
  for (int i = 0; i < pulses; i++) { digitalWrite(PIN_MOTOR, HIGH); delay(onMs); digitalWrite(PIN_MOTOR, LOW); delay(150); }
}

void say(const String& id) {             // /<LANG_FOLDER>/<id>.mp3 on the SD card
  Serial.printf("voice %02d/%s.mp3\n", langFolder, id.c_str());
  if (hasDf) { if (useRoot) df.play(id.toInt()); else df.playFolder(langFolder, id.toInt()); }
}

// green solid · yellow slow blink (1 Hz) · red fast blink (4 Hz) · fall = red/blue flash · blue blink = no connection
void updateLed() {
  unsigned long now = millis();
  if (now < fallUntil) { bool p = (now / 150) % 2; rgb(p, 0, !p); return; }
  int period = level == 2 ? 125 : level == 1 ? 500 : 0;
  if (level == 0) { rgb(0, 1, 0); return; }
  if (level < 0)  { rgb(0, 0, (now / 1000) % 2); return; }
  if (now - tBlink >= (unsigned long)period) { tBlink = now; blinkOn = !blinkOn; }
  if (level == 1) rgb(blinkOn, blinkOn, 0); else rgb(blinkOn, 0, 0);
}

void setLevel(int lv, const String& id) {
  if (lv == level && id == alertId) return;
  bool rising = lv > level;
  level = lv; alertId = id; acked = false;
  Serial.printf("LEVEL %d  alert %s\n", level, alertId.c_str());
  if (lv == 2)      { vibrate(3, 400); say(id); }
  else if (lv == 1) { vibrate(1, 400); say(id); }
  else if (lv == 0 && !rising) say("001");        // back to safe
}

// ---------------------------------------------------------------- MPU6050 (raw)
void mpuWrite(uint8_t reg, uint8_t val) { Wire.beginTransmission(MPU_ADDR); Wire.write(reg); Wire.write(val); Wire.endTransmission(); }

bool mpuBegin() {
  const uint8_t cands[4] = {0x68, 0x69, 0x19, 0x18};
  for (int i = 0; i < 4; i++) {
    Wire.beginTransmission(cands[i]);
    if (Wire.endTransmission() != 0) continue;
    MPU_ADDR = cands[i]; isLis = MPU_ADDR < 0x60;
    if (isLis) { mpuWrite(0x20, 0x57); mpuWrite(0x23, 0x28); }   // LIS3DH: 100 Hz XYZ, +-8 g high-res
    else       { mpuWrite(0x6B, 0x00); mpuWrite(0x1C, 0x10); }   // MPU6050: wake, +-8 g (4096 LSB/g)
    return true;
  }
  return false;
}

float accelG() {          // total acceleration in g
  if (isLis) {
    Wire.beginTransmission(MPU_ADDR); Wire.write(0xA8); Wire.endTransmission(false);
    Wire.requestFrom(MPU_ADDR, (uint8_t)6);
    if (Wire.available() < 6) return 1.0;
    int16_t v[3]; for (int i = 0; i < 3; i++) { uint8_t lo = Wire.read(), hi = Wire.read(); v[i] = (int16_t)(hi << 8 | lo) >> 4; }
    return sqrt((float)v[0] * v[0] + (float)v[1] * v[1] + (float)v[2] * v[2]) * 0.004;
  }
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x3B); Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, (uint8_t)6);
  if (Wire.available() < 6) return 1.0;
  int16_t x = Wire.read() << 8 | Wire.read(), y = Wire.read() << 8 | Wire.read(), z = Wire.read() << 8 | Wire.read();
  return sqrt((float)x * x + (float)y * y + (float)z * z) / 4096.0;
}

// Fall = free-fall (< 0.4 g) followed within 1 s by an impact (> 2.5 g)
bool checkFall() {
  static unsigned long freeFallAt = 0;
  float g = accelG();
  unsigned long now = millis();
  if (g < 0.4) freeFallAt = now;
  if (freeFallAt && now - freeFallAt < 1000 && g > 2.5) { freeFallAt = 0; return true; }
  if (freeFallAt && now - freeFallAt >= 1000) freeFallAt = 0;
  return false;
}

// ---------------------------------------------------------------- network
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // lower Wi-Fi peak current (power bank)
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) delay(250);
  if (WiFi.status() == WL_CONNECTED) Serial.printf("WiFi OK  helmet IP %s  -> server %s\n", WiFi.localIP().toString().c_str(), API_BASE);
  else Serial.println("WiFi NOT connected -> check WIFI_SSID / WIFI_PASSWORD (2.4 GHz only)");
}

void poll() {
  connectWiFi();
  if (WiFi.status() != WL_CONNECTED) { online = false; return; }
  HTTPClient http;
  http.begin(String(API_BASE) + "/status/" + zone + "?worker_id=" + WORKER_ID);
  int code = http.GET();
  if (code == 200) {
    JsonDocument d;
    if (!deserializeJson(d, http.getString())) {
      online = true;
      int lf = d["lang"] | langFolder;                          // language chosen on the website
      if (lf != langFolder) {
        langFolder = lf;
        Serial.printf("Language changed from website -> folder %02d\n", langFolder);
        say(level >= 1 ? alertId : String("001"));             // repeat the current message in the new language
      }
      const char* az = d["assigned_zone"] | (const char*)nullptr;
      if (az && zone != az) { zone = az; Serial.printf("Zone re-assigned -> %s\n", az); }
      setLevel(d["level"] | 0, String((const char*)(d["alert_id"] | "006")));
      if (d["demo_fall"] | false) { Serial.println("Demo fall from website"); startFall(); }
    }
  } else {
    online = false;
    Serial.printf("GET /status -> %d  (-1 = laptop not reachable: server running? IP in API_BASE right? firewall?)\n", code);
  }
  http.end();
}

void postEvent(const char* path, const char* type) {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  http.begin(String(API_BASE) + path);
  http.addHeader("Content-Type", "application/json");
  String body = String("{\"worker_id\":\"") + WORKER_ID + "\",\"zone_id\":\"" + zone + "\",\"type\":\"" + type + "\"}";
  Serial.printf("POST %s %s -> %d\n", path, type, http.POST(body));
  http.end();
}

// Stage 1: fall detected -> alarm on the tag, worker has 10 s to tap "I'm OK"
void startFall() {
  if (fallPendingAt) return;
  Serial.println("FALL DETECTED - tap the touch button within 10 s to cancel");
  fallPendingAt = millis();
  fallUntil = millis() + FALL_CANCEL_MS;
  vibrate(5, 250);
  say("005");
  if (!USE_TOUCH) { fallPendingAt = 0; fallUntil = millis() + 15000; postEvent("/fall", "fall"); }
}

// Stage 2: no tap -> report to the engineer
void checkFallTimeout() {
  if (fallPendingAt && millis() - fallPendingAt >= FALL_CANCEL_MS) {
    fallPendingAt = 0;
    fallUntil = millis() + 15000;
    postEvent("/fall", "fall");
  }
}

// Touch: cancel a pending fall, or acknowledge a danger alert
void onTouch() {
  if (fallPendingAt) {
    fallPendingAt = 0; fallUntil = 0;
    Serial.println("Fall cancelled by worker (I'm OK)");
    rgb(0, 1, 0); delay(400);
    postEvent("/event", "fall_cancelled");
  } else if (level >= 1 && !acked) {
    acked = true;
    Serial.println("Alert acknowledged by worker");
    rgb(0, 0, 1); delay(300);
    postEvent("/event", "ack");
  }
}

// SOS: hold the touch button 3 s -> same alarm and report as a fall (works even without the accelerometer)
unsigned long tMpuRetry = 0;
void checkSos() {
  static unsigned long heldSince = 0; static bool fired = false;
  bool held = USE_TOUCH && digitalRead(PIN_TOUCH) == HIGH;
  if (!held) { heldSince = 0; fired = false; return; }
  if (!heldSince) heldSince = millis();
  if (!fired && millis() - heldSince > 3000) {
    fired = true;
    Serial.println("SOS - touch held 3 s");
    fallPendingAt = 0; fallUntil = millis() + 15000;
    vibrate(5, 250); say("005");
    postEvent("/fall", "sos");
  }
}

bool touched() {               // rising edge of the TTP223 output
  static bool last = false;
  bool now = USE_TOUCH && digitalRead(PIN_TOUCH) == HIGH;
  bool edge = now && !last; last = now;
  return edge;
}

// ---------------------------------------------------------------- setup / loop
void selfTest() {
  Serial.println("self-test: green, yellow, red, blue, vibration, voice 001");
  rgb(0,1,0); delay(500); rgb(1,1,0); delay(500); rgb(1,0,0); delay(500); rgb(0,0,1); delay(500); rgb(0,0,0);
  vibrate(2, 300); say("001");
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);   // DFPlayer + Wi-Fi start-up can dip the supply; keep running
  Serial.begin(115200); delay(800);
  pinMode(PIN_R, OUTPUT); pinMode(PIN_G, OUTPUT); pinMode(PIN_B, OUTPUT); pinMode(PIN_MOTOR, OUTPUT);
  pinMode(PIN_TOUCH, INPUT_PULLDOWN);
  Wire.begin(21, 22);
  hasMpu = mpuBegin();
  if (!hasMpu) { Wire.end(); Wire.begin(22, 21); hasMpu = mpuBegin(); if (hasMpu) Serial.println("Accel found with SDA/SCL swapped (works, or swap the 2 wires)"); }
  dfSerial.begin(9600, SERIAL_8N1, DF_RX, DF_TX);
  delay(1000);                                   // DFPlayer needs time after power-up
  hasDf = df.begin(dfSerial);
  if (!hasDf) { delay(500); hasDf = df.begin(dfSerial, true, false); }   // some black clones (MP3-TF-16P) need no-ACK mode
  if (hasDf) {
    df.setTimeOut(600);
    df.volume(20);                               // 0..30 (lower = less current, fewer resets)
    useRoot = !SD_FOLDERS;                       // clone chips report folder counts as -1 even when folders exist, so don't auto-detect
  }
  Serial.printf("Accel %s (0x%02X) · DFPlayer %s%s\n", hasMpu ? "OK" : "NOT FOUND", MPU_ADDR,
                hasDf ? "OK" : "NOT FOUND (check SD card + wiring)", useRoot ? " · playing by file order" : "");
  selfTest();
  connectWiFi();
}

void loop() {
  unsigned long now = millis();
  if (now - tPoll >= POLL_MS || tPoll == 0) { tPoll = now; poll(); }
  if (hasMpu && checkFall()) startFall();
  checkFallTimeout();
  if (touched()) onTouch();
  checkSos();
  if (!hasMpu && now - tMpuRetry > 10000) {          // sensor came loose? keep trying to find it again
    tMpuRetry = now; hasMpu = mpuBegin();
    if (!hasMpu) { Wire.end(); Wire.begin(22, 21); hasMpu = mpuBegin(); if (!hasMpu) { Wire.end(); Wire.begin(21, 22); } }
    if (hasMpu) Serial.println("Accel found again");
  }

  if (Serial.available()) {                      // demo / test commands
    char c = Serial.read();
    if (c == '0') setLevel(0, "001");
    if (c == '1') setLevel(1, "002");
    if (c == '2') setLevel(2, "003");
    if (c == 'w') setLevel(2, "004");
    if (c == 'f') startFall();
    if (c == 'k') onTouch();          // same as tapping the touch button
    if (c == 't') selfTest();
  }
  updateLed();
  delay(20);
}
