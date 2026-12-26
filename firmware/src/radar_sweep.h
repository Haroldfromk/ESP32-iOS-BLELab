// 서보를 돌리며 초음파로 재는 레이더. 1-5의 updateRadar()를 옮겨 왔다
#pragma once

#include <Arduino.h>

namespace radar_sweep {

constexpr int ANGLE_STEP = 3;
constexpr int POINT_COUNT = 180 / ANGLE_STEP + 1;  // 0, 3, 6, … 180 = 61곳

void start(uint32_t nowMs);
void stop();
bool running();

struct Point {
  uint8_t angle;
  uint16_t cm;  // 못 재면 proto::DISTANCE_NONE
};
// loop()마다 부른다. 이번에 한 곳을 쟀으면 true와 그 점을 준다 (60ms에 한 번)
bool update(uint32_t nowMs, Point& point);

uint8_t currentAngle();
const uint16_t* distances();  // 각도별로 마지막에 잰 거리 61개. OLED가 그릴 때 본다

}  // namespace radar_sweep
