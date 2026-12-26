// 보드에 꽂은 부품들: LED, 버튼, 서보, 초음파, 부저. 전부 Phase 1에서 써 본 코드를 옮겨 왔다
#pragma once

#include <Arduino.h>

namespace parts {

void begin();

void setLed(bool on);

// loop()마다 부른다. 방금 눌렸으면 그때 한 번만 true (30ms 디바운스)
bool buttonPressed(uint32_t nowMs);

void moveServo(uint8_t angle);  // 0~180도

// 거리를 한 번 잰다. 못 재면 proto::DISTANCE_NONE. 앞이 비어 있으면 최대 12ms가 걸린다
uint16_t measureCm();

void beep(uint32_t nowMs);          // 짧게 한 번 울리기 시작
void updateBuzzer(uint32_t nowMs);  // loop()마다. 울릴 만큼 울렸으면 끈다

}  // namespace parts
