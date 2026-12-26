// OLED 화면 세 가지: 평소, 초음파 레이더, 주변 BLE 기기 수
#pragma once

#include <Arduino.h>

namespace screen {

void begin();  // OLED가 없어도 나머지는 돌아간다

struct Home {
  bool connected;
  bool ledOn;
  uint8_t servoAngle;
  uint16_t cm;
  const char* text;  // 앱이 보낸 글자
};
void drawHome(const Home& home);

void drawSonar(uint8_t angle, uint16_t lastCm, const uint16_t* cmByAngle);

void drawBle(bool connected, uint16_t total, uint16_t apple, uint16_t targets, uint8_t windowSec);

}  // namespace screen
