#include "parts.h"

#include <Protocol.h>

#include "pins.h"
#include "serial_log.h"

namespace parts {

// ---------- 서보 (1-4와 같음) ----------
constexpr uint32_t SERVO_FREQ_HZ = 50;
constexpr uint32_t SERVO_PERIOD_US = 20000;
constexpr uint32_t SERVO_MIN_US = 500;   // 0도
constexpr uint32_t SERVO_MAX_US = 2400;  // 180도
constexpr uint8_t SERVO_BITS = 14;
constexpr uint32_t SERVO_DUTY_MAX = (1u << SERVO_BITS) - 1;

// ---------- 초음파 (1-5와 같음) ----------
constexpr unsigned long ECHO_TIMEOUT_US = 12000;  // 약 2m
constexpr unsigned long MIN_CM = 2;

// ---------- 부저 (1-3과 같은 2kHz) ----------
constexpr uint32_t BEEP_FREQ_HZ = 2000;
constexpr uint8_t BEEP_BITS = 10;
constexpr uint32_t BEEP_DUTY = 512;  // 1024의 절반
constexpr uint32_t BEEP_MS = 80;
static bool beeping = false;
static uint32_t beepStartedMs = 0;

// ---------- 버튼 (1-1과 같음) ----------
constexpr uint32_t DEBOUNCE_MS = 30;
static int rawState = HIGH;
static int stableState = HIGH;
static uint32_t rawChangedMs = 0;

void begin() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  rawState = stableState = digitalRead(BUTTON_PIN);

  pinMode(TRIG_PIN, OUTPUT);
  digitalWrite(TRIG_PIN, LOW);
  pinMode(ECHO_PIN, INPUT);  // 풀업 없음. 분배기의 2kΩ이 이미 GND로 끌어내린다

  if (!ledcAttach(SERVO_PIN, SERVO_FREQ_HZ, SERVO_BITS)) LOG("ERR", "servo ledcAttach failed");
  if (!ledcAttach(BUZZER_PIN, BEEP_FREQ_HZ, BEEP_BITS)) LOG("ERR", "buzzer ledcAttach failed");
  ledcWrite(BUZZER_PIN, 0);
}

void setLed(bool on) { digitalWrite(LED_PIN, on ? HIGH : LOW); }

bool buttonPressed(uint32_t nowMs) {
  int reading = digitalRead(BUTTON_PIN);
  if (reading != rawState) {
    rawState = reading;
    rawChangedMs = nowMs;
  }
  if (nowMs - rawChangedMs >= DEBOUNCE_MS && rawState != stableState) {
    stableState = rawState;
    return stableState == LOW;  // LOW = 눌림. 뗀 순간은 false로 넘긴다
  }
  return false;
}

void moveServo(uint8_t angle) {
  uint32_t us = SERVO_MIN_US + (uint32_t)angle * (SERVO_MAX_US - SERVO_MIN_US) / 180;
  ledcWrite(SERVO_PIN, us * SERVO_DUTY_MAX / SERVO_PERIOD_US);
}

uint16_t measureCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long echoUs = pulseIn(ECHO_PIN, HIGH, ECHO_TIMEOUT_US);
  if (echoUs == 0) return proto::DISTANCE_NONE;
  unsigned long cm = (echoUs + 29) / 58;  // 58로 나누면서 반올림
  return cm < MIN_CM ? proto::DISTANCE_NONE : (uint16_t)cm;
}

void beep(uint32_t nowMs) {
  ledcWrite(BUZZER_PIN, BEEP_DUTY);
  beeping = true;
  beepStartedMs = nowMs;
}

void updateBuzzer(uint32_t nowMs) {
  if (beeping && nowMs - beepStartedMs >= BEEP_MS) {
    ledcWrite(BUZZER_PIN, 0);
    beeping = false;
  }
}

}  // namespace parts
