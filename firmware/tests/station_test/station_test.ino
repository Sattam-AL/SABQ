// SABQ — station parts test (run this BEFORE station.ino)
// Tests every part one by one and prints PASS/FAIL in Serial Monitor (115200).
// Libraries: Adafruit SHT31, Adafruit SSD1306, Adafruit GFX, LiquidCrystal I2C
// Board: "ESP32 Dev Module"

#include <Wire.h>
#include <Adafruit_SHT31.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LiquidCrystal_I2C.h>

#define PIN_SOUND  34
#define PIN_BUZZER 25
#define PIN_LED_G  26
#define PIN_LED_R  27
#define PIN_RELAY  33

Adafruit_SHT31 sht;
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
LiquidCrystal_I2C* lcd = nullptr;
bool hasSht = false, hasOled = false;
uint8_t lcdAddr = 0;

bool ping(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

void setup() {
  Serial.begin(115200); delay(1500);
  Serial.println("\n===== SABQ station test =====");
  pinMode(PIN_BUZZER, OUTPUT); pinMode(PIN_LED_G, OUTPUT); pinMode(PIN_LED_R, OUTPUT); pinMode(PIN_RELAY, OUTPUT);
  Wire.begin(21, 22);

  // 1) I2C scan
  Serial.print("[1] I2C devices found:");
  int n = 0;
  for (uint8_t a = 1; a < 127; a++) if (ping(a)) { Serial.printf(" 0x%02X", a); n++; }
  Serial.printf("  (%d)\n", n);
  if (n == 0) Serial.println("    FAIL: nothing on I2C -> check SDA=21, SCL=22, VCC, GND");

  // 2) SHT31
  hasSht = sht.begin(0x44) || sht.begin(0x45);
  Serial.printf("[2] SHT31 ........ %s\n", hasSht ? "PASS" : "FAIL (expected 0x44)");

  // 3) OLED
  hasOled = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C) || oled.begin(SSD1306_SWITCHCAPVCC, 0x3D);
  Serial.printf("[3] OLED ......... %s\n", hasOled ? "PASS (look at the screen)" : "FAIL (expected 0x3C)");
  if (hasOled) { oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(2); oled.setCursor(0, 0); oled.println("SABQ"); oled.setTextSize(1); oled.println("OLED OK"); oled.display(); }

  // 4) LCD 1602 (auto address)
  if (ping(0x27)) lcdAddr = 0x27; else if (ping(0x3F)) lcdAddr = 0x3F;
  if (lcdAddr) { lcd = new LiquidCrystal_I2C(lcdAddr, 16, 2); lcd->init(); lcd->backlight(); lcd->print("SABQ LCD OK"); lcd->setCursor(0, 1); lcd->printf("addr 0x%02X", lcdAddr); }
  Serial.printf("[4] LCD 1602 ..... %s", lcdAddr ? "PASS" : "FAIL (expected 0x27 or 0x3F, VCC on 5V/VIN)\n");
  if (lcdAddr) Serial.printf(" at 0x%02X -> if blank, turn the blue contrast screw on the back\n", lcdAddr);

  // 5) LEDs, buzzer, relay
  Serial.println("[5] Green LED -> Red LED -> Buzzer -> Relay (watch & listen)");
  digitalWrite(PIN_LED_G, HIGH); delay(700); digitalWrite(PIN_LED_G, LOW);
  digitalWrite(PIN_LED_R, HIGH); delay(700); digitalWrite(PIN_LED_R, LOW);
  tone(PIN_BUZZER, 2000, 400); delay(600);
  digitalWrite(PIN_RELAY, HIGH); delay(700); digitalWrite(PIN_RELAY, LOW);   // relay should click
  Serial.println("\nLive readings every second (clap near the sound sensor):");
}

void loop() {
  float t = hasSht ? sht.readTemperature() : NAN, h = hasSht ? sht.readHumidity() : NAN;
  int lo = 4095, hi = 0; unsigned long t0 = millis();
  while (millis() - t0 < 50) { int v = analogRead(PIN_SOUND); lo = min(lo, v); hi = max(hi, v); }
  int p2p = hi - lo;
  Serial.printf("T=%.1fC  H=%.0f%%  sound p2p=%d  %s\n", t, h, p2p, p2p > 300 ? "<-- LOUD" : "");
  if (hasOled) {
    oled.clearDisplay(); oled.setTextSize(2); oled.setCursor(0, 0); oled.printf("%.1fC", t);
    oled.setCursor(0, 22); oled.printf("%.0f%%", h); oled.setTextSize(1); oled.setCursor(0, 48); oled.printf("sound %d", p2p); oled.display();
  }
  digitalWrite(PIN_LED_R, p2p > 300);      // red LED reacts to loud sound
  delay(1000);
}
