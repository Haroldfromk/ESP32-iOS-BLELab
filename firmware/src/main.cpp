// BLE Radar 펌웨어. 아이폰 앱이 붙는 상대편이다.
//
// 파일마다 맡은 일
//   lib/Protocol       바이트 만들기와 읽기 (docs/protocol.md)
//   lib/DeviceTable    주변 BLE 기기 표, RSSI 평균
//   ble_peripheral     서비스, 광고, 연결, 구독, Write
//   ble_scanner        주변 광고 듣기
//   radar_sweep        서보 + 초음파 레이더
//   parts, screen      LED, 버튼, 서보, 초음파, 부저, OLED
//   main (여기)        위의 것들을 언제 부를지
//
// 평소에는 Control Service(Phase 2)가 돈다.
// 앱이 radarFrame을 구독하면 초음파 레이더(Phase 3), config로 모드를 01로 바꾸면 BLE 레이더(Phase 4)가 된다.
#include <Arduino.h>
#include <Protocol.h>

#include "ble_peripheral.h"
#include "ble_scanner.h"
#include "parts.h"
#include "radar_sweep.h"
#include "screen.h"
#include "serial_log.h"

constexpr uint32_t DISTANCE_MS = 200;       // 거리 알림 간격 (계약)
constexpr uint32_t DEVICE_FRAME_MS = 1000;  // 감지 프레임 간격 (계약)
constexpr uint32_t COUNT_FRAME_MS = 5000;   // 기기 수 프레임 간격 (계약)
constexpr uint32_t SCREEN_MS = 200;         // OLED 한 장 보내는 데 약 25ms가 걸려서 자주 그리지 않는다

// 감지 대상이 이보다 강하게 잡히면(= 가까우면) 부저를 울린다
constexpr int8_t BUZZER_RSSI = -50;
constexpr uint32_t BUZZER_REST_MS = 3000;

static bool ledOn = false;
static uint8_t servoAngle = 90;
static uint8_t mode = proto::MODE_SONAR;
static int8_t threshold = proto::THRESHOLD_DEFAULT;
static char text[proto::TEXT_MAX_LEN + 1] = "";
static uint16_t lastCm = proto::DISTANCE_NONE;
static uint16_t targetCount = 0;

static uint32_t distanceAtMs = 0;
static uint32_t deviceFrameAtMs = 0;
static uint32_t countFrameAtMs = 0;
static uint32_t screenAtMs = 0;
static uint32_t buzzedAtMs = 0;

// 간격이 됐으면 true를 주고 시각을 새로 적는다. delay() 없이 여러 일을 번갈아 하려고 썼다
static bool every(uint32_t nowMs, uint32_t intervalMs, uint32_t& lastMs) {
  if (nowMs - lastMs < intervalMs) return false;
  lastMs = nowMs;
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1000);  // 시리얼 모니터가 붙을 시간. setup()에서 한 번만
  Serial.println();
  LOG("BOOT", "fw=%u.%u protocol=%u reset=%d", proto::FW_MAJOR, proto::FW_MINOR,
      proto::PROTOCOL_VERSION, (int)esp_reset_reason());

  parts::begin();
  parts::moveServo(servoAngle);
  screen::begin();
  ble::begin(servoAngle);
  ble_scanner::begin();
}

// ---------- 앱이 보낸 것 ----------
static void handleEvent(const ble::Event& event) {
  using Type = ble::Event::Type;
  switch (event.type) {
    case Type::Connected:
    case Type::Disconnected:
      screenAtMs = 0;  // 연결 표시는 바로 바뀌어야 눈으로 확인하기 쉽다
      break;
    case Type::LedSet:
      ledOn = event.value == 1;
      parts::setLed(ledOn);
      break;
    case Type::ServoSet:
      servoAngle = event.value;
      if (!radar_sweep::running()) parts::moveServo(servoAngle);
      break;
    case Type::TextSet:
      strlcpy(text, event.text, sizeof(text));
      screenAtMs = 0;
      break;
    case Type::ModeSet:
      if (mode == event.value) break;  // 같은 모드면 알림도 보내지 않는다
      mode = event.value;
      if (mode == proto::MODE_BLE) ble_scanner::start();
      else ble_scanner::stop();
      ble::sendStatus(mode, threshold);
      break;
    case Type::ThresholdSet:
      if (threshold == event.value) break;
      threshold = event.value;
      ble::sendStatus(mode, threshold);
      break;
  }
}

// ---------- 버튼 (2-0) ----------
static void updateButton(uint32_t now) {
  if (!parts::buttonPressed(now)) return;
  if (!ble::subscribed(ble::Char::Button)) {
    LOG("ERR", "button dropped, not subscribed");
    return;
  }
  uint8_t buf[proto::BUTTON_LEN];
  size_t len = proto::encodeButton(buf, ble::nextSeq(ble::Char::Button), proto::BUTTON_PRESSED);
  ble::send(ble::Char::Button, buf, len);
}

// ---------- 거리 (2-5) ----------
static void updateDistance(uint32_t now) {
  // 레이더가 도는 동안은 센서가 서보와 같이 움직이고 있어서 "앞의 거리"가 아니다
  if (radar_sweep::running() || !ble::subscribed(ble::Char::Distance)) return;
  if (!every(now, DISTANCE_MS, distanceAtMs)) return;

  lastCm = parts::measureCm();
  uint8_t buf[proto::DISTANCE_LEN];
  size_t len = proto::encodeDistance(buf, ble::nextSeq(ble::Char::Distance), lastCm);
  ble::send(ble::Char::Distance, buf, len);
}

// ---------- 초음파 레이더 (Phase 3) ----------
static void updateSonar(uint32_t now) {
  bool wanted = mode == proto::MODE_SONAR && ble::subscribed(ble::Char::RadarFrame);
  if (wanted != radar_sweep::running()) {
    ble::lockServo(wanted);
    if (wanted) {
      radar_sweep::start(now);
    } else {
      radar_sweep::stop();
      parts::moveServo(servoAngle);  // 앱이 마지막으로 정한 각도로 돌아간다
    }
  }

  radar_sweep::Point point;
  if (!radar_sweep::update(now, point)) return;
  lastCm = point.cm;
  uint8_t buf[proto::SONAR_FRAME_LEN];
  size_t len = proto::encodeSonarFrame(buf, ble::nextSeq(ble::Char::RadarFrame), point.angle,
                                       point.cm);
  ble::send(ble::Char::RadarFrame, buf, len);
}

// ---------- BLE 레이더 (Phase 4) ----------
static void sendDeviceFrame(DeviceTable::Entry& device, int8_t average) {
  uint8_t buf[proto::BLE_FRAME_LEN];
  size_t len = proto::encodeBleFrame(buf, ble::nextSeq(ble::Char::RadarFrame), device.id,
                                     device.company, average, device.isNew,
                                     proto::confidenceFromSamples(device.sampleCount));
  if (ble::send(ble::Char::RadarFrame, buf, len)) device.isNew = false;
}

// 1초마다: 감지 대상을 골라 보낸다 (4-2)
static void reportTargets(uint32_t now) {
  DeviceTable& table = ble_scanner::table();
  targetCount = 0;
  for (size_t i = 0; i < DeviceTable::CAPACITY; i++) {
    DeviceTable::Entry& device = table.at(i);
    if (!DeviceTable::seenWithin(device, now, DEVICE_FRAME_MS)) continue;
    if (!device.hasCompany || !proto::isTargetCompany(device.company)) continue;

    int8_t average = DeviceTable::averageRssi(device);
    // 마지막에 잰 원본과 평균을 나란히 찍었다. 평균이 얼마나 덜 출렁이는지 눈으로 보려고
    uint8_t last = (device.nextSample + DeviceTable::RSSI_SAMPLES - 1) % DeviceTable::RSSI_SAMPLES;
    LOG("SCAN", "target id=%08lX company=0x%04X raw=%d avg=%d n=%u", (unsigned long)device.id,
        device.company, device.samples[last], average, device.sampleCount);
    if (average < threshold) continue;

    targetCount++;
    sendDeviceFrame(device, average);
    if (average >= BUZZER_RSSI && every(now, BUZZER_REST_MS, buzzedAtMs)) parts::beep(now);
  }
}

// 5초마다: 주변 기기 수 (4-1)
static void reportCount(uint32_t now) {
  constexpr uint32_t WINDOW_MS = ble_scanner::COUNT_WINDOW_SEC * 1000UL;
  uint16_t total = ble_scanner::table().countSeen(now, WINDOW_MS);
  uint16_t apple = ble_scanner::table().countCompany(proto::COMPANY_APPLE, now, WINDOW_MS);
  LOG("SCAN", "count total=%u apple=%u window=%us", total, apple, ble_scanner::COUNT_WINDOW_SEC);

  uint8_t buf[proto::COUNT_FRAME_LEN];
  size_t len = proto::encodeCountFrame(buf, ble::nextSeq(ble::Char::RadarFrame), total, apple,
                                       ble_scanner::COUNT_WINDOW_SEC);
  ble::send(ble::Char::RadarFrame, buf, len);
}

static void updateBleRadar(uint32_t now) {
  if (mode != proto::MODE_BLE) return;
  ble_scanner::update(now);
  if (every(now, DEVICE_FRAME_MS, deviceFrameAtMs)) reportTargets(now);
  if (every(now, COUNT_FRAME_MS, countFrameAtMs)) reportCount(now);
}

// ---------- OLED ----------
static void updateScreen(uint32_t now) {
  if (!every(now, SCREEN_MS, screenAtMs)) return;
  if (radar_sweep::running()) {
    screen::drawSonar(radar_sweep::currentAngle(), lastCm, radar_sweep::distances());
  } else if (mode == proto::MODE_BLE) {
    constexpr uint32_t WINDOW_MS = ble_scanner::COUNT_WINDOW_SEC * 1000UL;
    screen::drawBle(ble::connected(), ble_scanner::table().countSeen(now, WINDOW_MS),
                    ble_scanner::table().countCompany(proto::COMPANY_APPLE, now, WINDOW_MS),
                    targetCount, ble_scanner::COUNT_WINDOW_SEC);
  } else {
    screen::drawHome({ble::connected(), ledOn, servoAngle, lastCm, text});
  }
}

void loop() {
  uint32_t now = millis();

  ble::Event event;
  while (ble::nextEvent(event)) handleEvent(event);

  updateButton(now);
  updateDistance(now);
  updateSonar(now);
  updateBleRadar(now);
  parts::updateBuzzer(now);
  updateScreen(now);
}
