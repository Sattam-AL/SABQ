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
#include <DFRobotDFPlayerMini.h>

#define PIN_R     25
#define PIN_G     26
#define PIN_B     27
#define PIN_TOUCH 33
#define DF_RX     16
#define DF_TX     17
#define MPU_ADDR  0x68

HardwareSerial dfSerial(2);
DFRobotDFPlayerMini df;
bool hasMpu = false, hasDf = false;
int track = 1;

void line() { Serial.println("----------------------------------------"); }
void rgb(bool r, bool g, bool b) { digitalWrite(PIN_R, r); digitalWrite(PIN_G, g); digitalWrite(PIN_B, b); }

bool ping(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

float accelG() {
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x3B); Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, 6);
  if (Wire.available() < 6) return -1;
  int16_t x = Wire.read() << 8 | Wire.read(), y = Wire.read() << 8 | Wire.read(), z = Wire.read() << 8 | Wire.read();
  return sqrt((float)x * x + (float)y * y + (float)z * z) / 4096.0;   // +-8 g range
}

void setup() {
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

  // 2) I2C + MPU6050
  Wire.begin(21, 22);
  Serial.println("[I2C]   scanning D21/D22 ...");
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) if (ping(a)) { Serial.printf("[I2C]   found 0x%02X\n", a); found++; }
  if (!found) Serial.println("[I2C]   CHECK: nothing found -> MPU VCC 3.3V, GND, SDA D21, SCL D22");
  hasMpu = ping(MPU_ADDR) || ping(0x69);
  if (hasMpu) {
    Wire.beginTransmission(MPU_ADDR); Wire.write(0x6B); Wire.write(0x00); Wire.endTransmission();   // wake
    Wire.beginTransmission(MPU_ADDR); Wire.write(0x1C); Wire.write(0x10); Wire.endTransmission();   // +-8 g
    Serial.println("[MPU]   OK (0x68) -> lying still should read about 1.00 g");
  } else Serial.println("[MPU]   CHECK: not found at 0x68");

  // 3) Touch
  pinMode(PIN_TOUCH, INPUT_PULLDOWN);
  Serial.println("[TOUCH] tap the pad -> TOUCH = YES");

  // 4) DFPlayer
  dfSerial.begin(9600, SERIAL_8N1, DF_RX, DF_TX);
  delay(1200);
  hasDf = df.begin(dfSerial);
  if (!hasDf) { delay(500); hasDf = df.begin(dfSerial, true, false); }   // black clones need no-ACK mode
  if (hasDf) {
    df.volume(25);
    Serial.println("[DF]    OK -> playing folder 01 / 001.mp3 now");
    df.playFolder(1, 1);
  } else Serial.println("[DF]    CHECK: not found -> TX D16, RX D17 (1k), VCC 5V, GND, SD card in");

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
    if (hasDf) df.playFolder(1, track);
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
