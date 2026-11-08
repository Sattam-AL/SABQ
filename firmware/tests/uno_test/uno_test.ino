// SABQ — parts test on Arduino UNO (until the ESP32 arrives)
// Same parts as the station: SHT31, OLED, LCD1602 I2C, sound sensor, buzzer, LEDs.
// Wiring (UNO):  SDA -> A4, SCL -> A5, all VCC -> 5V, all GND -> GND
//                sound AO -> A0, buzzer + -> D8, green LED (+220Ω) -> D6, red LED (+220Ω) -> D7
// Serial Monitor 115200. Libraries: Adafruit SHT31, Adafruit SSD1306, Adafruit GFX, LiquidCrystal I2C

#include <Wire.h>
#include <Adafruit_SHT31.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LiquidCrystal_I2C.h>

#define PIN_SOUND  A0
#define PIN_BUZZER 8
#define PIN_LED_G  6
#define PIN_LED_R  7

Adafruit_SHT31 sht;
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
LiquidCrystal_I2C lcd27(0x27, 16, 2), lcd3F(0x3F, 16, 2);
LiquidCrystal_I2C* lcd = nullptr;
bool hasSht = false, hasOled = false;

bool ping(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT); pinMode(PIN_LED_G, OUTPUT); pinMode(PIN_LED_R, OUTPUT);
  Wire.begin();
  Serial.println(F("\n===== SABQ UNO test ====="));

  Serial.print(F("[1] I2C found:"));
  int n = 0;
  for (uint8_t a = 1; a < 127; a++) if (ping(a)) { Serial.print(F(" 0x")); Serial.print(a, HEX); n++; }
  Serial.println(n ? "" : "  NOTHING -> check SDA=A4, SCL=A5, 5V, GND");

  hasSht = sht.begin(0x44) || sht.begin(0x45);
  Serial.print(F("[2] SHT31 ..... ")); Serial.println(hasSht ? F("PASS") : F("FAIL"));

  hasOled = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  Serial.print(F("[3] OLED ...... ")); Serial.println(hasOled ? F("PASS") : F("FAIL"));

  if (ping(0x27)) lcd = &lcd27; else if (ping(0x3F)) lcd = &lcd3F;
  Serial.print(F("[4] LCD ....... ")); Serial.println(lcd ? F("PASS (blank? turn the blue screw)") : F("FAIL"));
  if (lcd) { lcd->init(); lcd->backlight(); lcd->print(F("SABQ LCD OK")); }

  Serial.println(F("[5] green -> red -> buzzer"));
  digitalWrite(PIN_LED_G, HIGH); delay(600); digitalWrite(PIN_LED_G, LOW);
  digitalWrite(PIN_LED_R, HIGH); delay(600); digitalWrite(PIN_LED_R, LOW);
  tone(PIN_BUZZER, 2000, 400); delay(500);
  Serial.println(F("Live readings (clap near the sound sensor):"));
}

void loop() {
  float t = hasSht ? sht.readTemperature() : NAN, h = hasSht ? sht.readHumidity() : NAN;
  int lo = 1023, hi = 0; unsigned long t0 = millis();
  while (millis() - t0 < 50) { int v = analogRead(PIN_SOUND); lo = min(lo, v); hi = max(hi, v); }
  int p2p = hi - lo;
  Serial.print(F("T=")); Serial.print(t, 1); Serial.print(F("C  H=")); Serial.print(h, 0);
  Serial.print(F("%  sound=")); Serial.println(p2p);
  if (hasOled) {
    oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(2); oled.setCursor(0, 0); oled.print(t, 1); oled.print(F("C"));
    oled.setCursor(0, 22); oled.print(h, 0); oled.print(F("%"));
    oled.setTextSize(1); oled.setCursor(0, 48); oled.print(F("sound ")); oled.print(p2p); oled.display();
  }
  if (lcd) { lcd->setCursor(0, 1); lcd->print(t, 1); lcd->print(F("C ")); lcd->print(h, 0); lcd->print(F("%   ")); }
  digitalWrite(PIN_LED_R, p2p > 75);       // red reacts to loud sound
  digitalWrite(PIN_LED_G, p2p <= 75);
  delay(1000);
}
