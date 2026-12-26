#include "screen.h"

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Protocol.h>
#include <Wire.h>

#include "pins.h"
#include "radar_sweep.h"
#include "serial_log.h"

namespace screen {

static Adafruit_SSD1306 display(128, 64, &Wire, -1);
static bool ready = false;

// 1-5의 반원 레이더와 같은 자리
constexpr int CX = 64;
constexpr int CY = 62;
constexpr int R = 60;
constexpr float RANGE_CM = 100;

void begin() {
  Wire.begin(SDA_PIN, SCL_PIN);
  for (uint8_t address : {0x3C, 0x3D}) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() != 0) continue;
    ready = display.begin(SSD1306_SWITCHCAPVCC, address);
    if (ready) LOG("BOOT", "oled=0x%02X", address);
    break;
  }
  if (!ready) LOG("ERR", "oled not found, serial only");
}

static void startPage() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
}

static void printCm(uint16_t cm) {
  if (cm == proto::DISTANCE_NONE) display.print("---");
  else display.printf("%ucm", cm);
}

void drawHome(const Home& home) {
  if (!ready) return;
  startPage();
  display.print(home.connected ? "BLE  CONNECTED" : "BLE  WAITING...");
  display.drawFastHLine(0, 11, 128, SSD1306_WHITE);
  display.setCursor(0, 16);
  display.printf("LED %s   SERVO %u", home.ledOn ? "ON " : "OFF", home.servoAngle);
  display.setCursor(0, 28);
  display.print("DIST ");
  printCm(home.cm);
  // 글자 하나가 6px이라 20글자가 한 줄(128px)에 들어간다
  display.setCursor(0, 48);
  display.print(home.text);
  display.display();
}

static int toX(int angle, float r) { return CX + (int)(r * cos(angle * PI / 180)); }
static int toY(int angle, float r) { return CY - (int)(r * sin(angle * PI / 180)); }

void drawSonar(uint8_t angle, uint16_t lastCm, const uint16_t* cmByAngle) {
  if (!ready) return;
  startPage();
  display.drawCircleHelper(CX, CY, R, 0x1 | 0x2, SSD1306_WHITE);
  display.drawCircleHelper(CX, CY, R / 2, 0x1 | 0x2, SSD1306_WHITE);
  display.drawFastHLine(CX - R, CY, R * 2 + 1, SSD1306_WHITE);
  for (int i = 0; i < radar_sweep::POINT_COUNT; i++) {
    if (cmByAngle[i] > RANGE_CM) continue;  // 못 잰 값(65535)도 여기서 같이 걸러진다
    float r = cmByAngle[i] / RANGE_CM * R;
    int a = i * radar_sweep::ANGLE_STEP;
    display.fillRect(toX(a, r) - 1, toY(a, r) - 1, 2, 2, SSD1306_WHITE);
  }
  display.drawLine(CX, CY, toX(angle, R), toY(angle, R), SSD1306_WHITE);
  display.setCursor(0, 0);
  display.printf("%u", angle);
  display.setCursor(98, 0);
  printCm(lastCm);
  display.display();
}

void drawBle(bool connected, uint16_t total, uint16_t apple, uint16_t targets, uint8_t windowSec) {
  if (!ready) return;
  startPage();
  display.printf("BLE DEVICES  %s", connected ? "CONN" : "WAIT");
  display.setTextSize(3);
  display.setCursor(0, 14);
  display.print(total);
  display.setTextSize(1);
  display.setCursor(70, 28);
  display.printf("in %us", windowSec);
  display.setCursor(0, 44);
  display.printf("APPLE  %u", apple);
  display.setCursor(0, 55);
  display.printf("TARGET %u", targets);
  display.display();
}

}  // namespace screen
