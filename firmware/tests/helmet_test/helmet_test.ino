// SABQ helmet — hardware test (no WiFi)
// Open Serial Monitor at 115200. Each part prints OK / CHECK.
// Library: DFRobotDFPlayerMini.  Pins match helmet_tag.ino.
//   RGB: R D25, G D26, B D27 (each with 220 ohm, common pin to GND)
//   MPU6050: SDA D21, SCL D22, VCC 3.3V
//   Touch TTP223: SIG D33, VCC 3.3V
//   DFPlayer: TX -> D16, RX -> D17 (through 1k), VCC 5V (VIN), speaker on SPK1/SPK2
//   SD card: folder 01 with 001.mp3, 002.mp3 ...
// While running: tap the touch pad -> plays the next sound, shake/drop -> FALL

#include <Wire.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include <DFRobotDFPlayerMini.h>

#define PIN_R     25
#define PIN_G     26
#define PIN_B     27
#define PIN_TOUCH 33
#define DF_RX     16
#define DF_TX     17
uint8_t MPU_ADDR = 0x68;   // auto: 0x68/0x69 = MPU6050, 0x18/0x19 = LIS3DH-type accelerometer
bool isLis = false;

HardwareSerial dfSerial(2);
DFRobotDFPlayerMini df;
bool hasMpu = false, hasDf = false, useRoot = false;   // useRoot: play by file order if folder 01 is not found
int track = 1;

void line() { Serial.println("----------------------------------------"); }
void rgb(bool r, bool g, bool b) { digitalWrite(PIN_R, r); digitalWrite(PIN_G, g); digitalWrite(PIN_B, b); }

bool ping(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

float accelG() {
  if (isLis) {   // LIS3DH: OUT_X_L 0x28 with auto-increment, little endian, high-res +-8 g = 4 mg/digit
    Wire.beginTransmission(MPU_ADDR); Wire.write(0xA8); Wire.endTransmission(false);
    Wire.requestFrom(MPU_ADDR, (uint8_t)6);
    if (Wire.available() < 6) return -1;
    int16_t v[3]; for (int i = 0; i < 3; i++) { uint8_t lo = Wire.read(), hi = Wire.read(); v[i] = (int16_t)(hi << 8 | lo) >> 4; }
    return sqrt((float)v[0] * v[0] + (float)v[1] * v[1] + (float)v[2] * v[2]) * 0.004;
  }
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x3B); Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, (uint8_t)6);
  if (Wire.available() < 6) return -1;
  int16_t x = Wire.read() << 8 | Wire.read(), y = Wire.read() << 8 | Wire.read(), z = Wire.read() << 8 | Wire.read();
  return sqrt((float)x * x + (float)y * y + (float)z * z) / 4096.0;   // +-8 g range
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);   // DFPlayer + speaker start-up can dip the supply; keep running
  Serial.begin(115200); delay(1500);
  line(); Serial.println("SABQ HELMET TEST"); line();

  // 1) RGB
  pinMode(PIN_R, OUTPUT); pinMode(PIN_G, OUTPUT); pinMode(PIN_B, OUTPUT);
  const char* names[4] = {"RED", "GREEN", "BLUE", "YELLOW (R+G)"};
  bool cols[4][3] = {{1,0,0},{0,1,0},{0,0,1},{1,1,0}};
  for (int i = 0; i < 4; i++) {
    rgb(cols[i][0], cols[i][1], cols[i][2]);
    Serial.printf("[RGB]   %s -> look at the LED\n", names[i]);
    delay(800);
  }
  rgb(0, 0, 0);

  // 2) I2C + MPU6050  (tries SDA D21/SCL D22, then the wires swapped)
  int sda = 21, scl = 22;
  for (int pass = 0; pass < 2 && !hasMpu; pass++) {
    if (pass == 1) { Wire.end(); sda = 22; scl = 21; }
    Wire.begin(sda, scl);
    Serial.printf("[I2C]   scanning SDA D%d / SCL D%d ...\n", sda, scl);
    for (uint8_t a = 1; a < 127; a++) if (ping(a)) Serial.printf("[I2C]   found 0x%02X\n", a);
    const uint8_t cands[4] = {0x68, 0x69, 0x19, 0x18};
    for (int i = 0; i < 4 && !hasMpu; i++) if (ping(cands[i])) { MPU_ADDR = cands[i]; hasMpu = true; }
  }
  if (hasMpu) {
    isLis = MPU_ADDR < 0x60;
    if (isLis) {
      Wire.beginTransmission(MPU_ADDR); Wire.write(0x0F); Wire.endTransmission(false);
      Wire.requestFrom(MPU_ADDR, (uint8_t)1); int who = Wire.available() ? Wire.read() : -1;
      Serial.printf("[MPU]   not an MPU6050: accelerometer at 0x%02X (WHO_AM_I 0x%02X) -> using it\n", MPU_ADDR, who);
      Wire.beginTransmission(MPU_ADDR); Wire.write(0x20); Wire.write(0x57); Wire.endTransmission();   // 100 Hz, XYZ on
      Wire.beginTransmission(MPU_ADDR); Wire.write(0x23); Wire.write(0x28); Wire.endTransmission();   // +-8 g, high-res
    } else {
      Wire.beginTransmission(MPU_ADDR); Wire.write(0x6B); Wire.write(0x00); Wire.endTransmission();   // wake
      Wire.beginTransmission(MPU_ADDR); Wire.write(0x1C); Wire.write(0x10); Wire.endTransmission();   // +-8 g
    }
    if (sda == 22) Serial.println("[MPU]   OK but SDA/SCL are SWAPPED -> swap the 2 wires (SDA to D21, SCL to D22)");
    else           Serial.println("[MPU]   OK -> lying still should read about 1.00 g");
  } else Serial.println("[MPU]   CHECK: not found -> MPU LED on? VCC 3.3V, GND, SDA D21, SCL D22");

  // 3) Touch
  pinMode(PIN_TOUCH, INPUT_PULLDOWN);
  Serial.println("[TOUCH] tap the pad -> TOUCH = YES");

  // 4) DFPlayer  (real handshake; tries TX/RX normal, then swapped)
  int rxPin = DF_RX, txPin = DF_TX;
  for (int pass = 0; pass < 4 && !hasDf; pass++) {
    dfSerial.end();
    if (pass % 2 == 1) { rxPin = DF_TX; txPin = DF_RX; } else { rxPin = DF_RX; txPin = DF_TX; }
    dfSerial.begin(9600, SERIAL_8N1, rxPin, txPin);
    delay(1500);
    hasDf = df.begin(dfSerial, true, pass < 2);
    df.setTimeOut(600);  // passes 2-3: no reset (some clone chips ignore reset)
  }
  if (hasDf) {
    if (rxPin != DF_RX) Serial.println("[DF]    OK but RX/TX are SWAPPED -> swap the 2 wires (DF TX to RX2, DF RX to TX2)");
    else                Serial.println("[DF]    OK (module answers)");
    delay(200);
    int files = df.readFileCounts();
    int f01   = df.readFileCountsInFolder(1);
    Serial.printf("[DF]    files on SD card: %d, in folder 01: %d\n", files, f01);
    useRoot = (f01 <= 0);   // clone chips often answer -1 here even when the card works -> play by file order
    if (files <= 0) Serial.println("[DF]    file count not reported (normal on some chips) -> trying to play anyway");
    else if (useRoot) Serial.println("[DF]    no folder 01 found -> playing files by order instead (play 1, 2, 3...)");
    df.volume(18);   // lower volume = less current, fewer resets
    if (useRoot) df.play(1); else df.playFolder(1, 1);
    Serial.println("[DF]    playing 01/001.mp3 -> blue LED on the module should light, sound from speaker");
  } else Serial.println("[DF]    CHECK: no answer -> VCC 5V, GND, TX to RX2(D16), RX to TX2(D17)");

  line();
  Serial.println("LIVE every 0.5 s. Try: tap the pad (plays next sound), shake or drop softly (FALL)");
  line();
}

void loop() {
  static unsigned long tPrint = 0, freeFallAt = 0;
  static bool lastTouch = false;
  unsigned long now = millis();

  float g = hasMpu ? accelG() : -1;
  bool touch = digitalRead(PIN_TOUCH) == HIGH;

  // fall = free-fall (< 0.4 g) then impact (> 2.5 g) within 1 s  (same rule as helmet_tag.ino)
  if (hasMpu) {
    if (g >= 0 && g < 0.4) freeFallAt = now;
    if (freeFallAt && now - freeFallAt < 1000 && g > 2.5) {
      freeFallAt = 0;
      Serial.println(">>> FALL DETECTED");
      for (int i = 0; i < 6; i++) { rgb(1, 0, 0); delay(120); rgb(0, 0, 1); delay(120); }
    }
    if (freeFallAt && now - freeFallAt >= 1000) freeFallAt = 0;
  }

  if (touch && !lastTouch) {
    track = track % 5 + 1;
    Serial.printf(">>> TOUCH -> playing 01/%03d.mp3\n", track);
    if (hasDf) { if (useRoot) df.play(track); else df.playFolder(1, track); }
  }
  lastTouch = touch;

  // LED shows state: green = idle, yellow = touching, red = shaking
  if (g > 1.6) rgb(1, 0, 0); else if (touch) rgb(1, 1, 0); else rgb(0, 1, 0);

  if (now - tPrint >= 500) {
    tPrint = now;
    if (hasMpu) Serial.printf("MPU: %.2f g%s", g, (g < 0) ? " CHECK" : "");
    else        Serial.print("MPU: CHECK");
    Serial.printf(" | TOUCH: %s | DF: %s\n", touch ? "YES" : "-", hasDf ? "OK" : "CHECK");
  }
  delay(10);
}
