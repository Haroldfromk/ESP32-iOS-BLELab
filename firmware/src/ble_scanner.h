// 주변 BLE 광고를 듣는 쪽. 듣기만 하고 말을 걸거나 연결하지 않는다
#pragma once

#include <Arduino.h>
#include <DeviceTable.h>

namespace ble_scanner {

// 주변 기기 수를 셀 때 쓰는 시간 창. 30초, 60초로 바꿔 가며 숫자가 얼마나 달라지는지 본다
constexpr uint8_t COUNT_WINDOW_SEC = 30;

void begin();  // ble::begin() 뒤에 부른다
void start();
void stop();
bool running();

// loop()마다. 그동안 들은 광고를 표에 옮겨 적고 SCAN 줄을 찍는다
void update(uint32_t nowMs);

DeviceTable& table();

}  // namespace ble_scanner
