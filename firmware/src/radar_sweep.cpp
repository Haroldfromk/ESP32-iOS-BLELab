#include "radar_sweep.h"

#include <Protocol.h>

#include "parts.h"

namespace radar_sweep {

// 한 칸에 60ms. 서보가 3도를 가서 멈출 시간이고, 앞 메아리가 잦아들 시간이기도 하다.
// BLE로는 1초에 약 17번 나간다
constexpr uint32_t STEP_MS = 60;
// 처음 시작할 때 서보가 0도까지 돌아올 시간
constexpr uint32_t FIRST_MOVE_MS = 600;

static bool isRunning = false;
static int angle = 0;
static int direction = 1;
static uint32_t nextStepMs = 0;
static uint16_t cmByAngle[POINT_COUNT];

void start(uint32_t nowMs) {
  isRunning = true;
  angle = 0;
  direction = 1;
  nextStepMs = nowMs + FIRST_MOVE_MS;
  for (uint16_t& cm : cmByAngle) cm = proto::DISTANCE_NONE;
  parts::moveServo(0);
}

void stop() { isRunning = false; }
bool running() { return isRunning; }
uint8_t currentAngle() { return angle; }
const uint16_t* distances() { return cmByAngle; }

bool update(uint32_t nowMs, Point& point) {
  if (!isRunning || (int32_t)(nowMs - nextStepMs) < 0) return false;
  nextStepMs = nowMs + STEP_MS;

  // 서보는 지난번에 이 각도로 보냈으니 이미 도착해 있다. 재고 나서 다음 각도로 보냈다.
  // 순서를 바꾸면 움직이는 중에 재게 되어 각도와 거리가 어긋난다
  point.angle = angle;
  point.cm = parts::measureCm();
  cmByAngle[angle / ANGLE_STEP] = point.cm;

  if (angle + direction * ANGLE_STEP > 180 || angle + direction * ANGLE_STEP < 0) {
    direction = -direction;
  }
  angle += direction * ANGLE_STEP;
  parts::moveServo(angle);
  return true;
}

}  // namespace radar_sweep
