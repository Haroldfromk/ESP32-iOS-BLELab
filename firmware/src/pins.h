// Phase 1에서 꽂은 배선 그대로. 핀을 옮기면 여기만 고친다
#pragma once

constexpr int LED_PIN = 26;     // 220Ω -> LED -> GND
constexpr int BUTTON_PIN = 13;  // 버튼 -> GND, 내부 풀업
constexpr int SDA_PIN = 21;     // OLED
constexpr int SCL_PIN = 22;     // OLED
constexpr int TRIG_PIN = 18;    // 초음파
constexpr int ECHO_PIN = 19;    // 초음파, 1kΩ/2kΩ 분배기를 거쳐 들어온다
constexpr int BUZZER_PIN = 25;  // 100Ω -> 부저
constexpr int SERVO_PIN = 27;   // 서보 주황 선. 전원은 전원 모듈에서 따로
