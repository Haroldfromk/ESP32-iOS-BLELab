#include "Protocol.h"

namespace proto {

// ---------- 숫자를 바이트로 ----------
// 리틀 엔디언: 작은 자리부터 보낸다. 300 = 0x012C 이니까 2C 01 순서로 나간다.
// 메모리를 통째로 복사(memcpy)하지 않고 한 바이트씩 꺼냈다.
// 이러면 어떤 칩에서 돌려도 순서가 같고, 구조체 사이에 빈 칸이 끼는 문제도 없다
static void putU16(uint8_t* out, uint16_t v) {
  out[0] = v & 0xFF;
  out[1] = v >> 8;
}

static void putU32(uint8_t* out, uint32_t v) {
  out[0] = v & 0xFF;
  out[1] = (v >> 8) & 0xFF;
  out[2] = (v >> 16) & 0xFF;
  out[3] = v >> 24;
}

// ---------- Control Service ----------
size_t encodeButton(uint8_t* out, uint8_t seq, uint8_t event) {
  out[0] = seq;
  out[1] = event;
  return BUTTON_LEN;
}

size_t encodeDistance(uint8_t* out, uint8_t seq, uint16_t cm) {
  out[0] = seq;
  putU16(out + 1, cm);
  return DISTANCE_LEN;
}

// ---------- Radar Service ----------
// 세 프레임 모두 0번은 종류, 1번은 seq로 맞췄다.
// 받는 쪽이 종류를 몰라도 seq는 같은 자리에서 읽을 수 있다
size_t encodeSonarFrame(uint8_t* out, uint8_t seq, uint8_t angle, uint16_t cm) {
  out[0] = FRAME_SONAR;
  out[1] = seq;
  out[2] = angle;
  putU16(out + 3, cm);
  return SONAR_FRAME_LEN;
}

size_t encodeBleFrame(uint8_t* out, uint8_t seq, uint32_t id, uint16_t company, int8_t rssi,
                      bool isNew, uint8_t confidence) {
  out[0] = FRAME_BLE;
  out[1] = seq;
  putU32(out + 2, id);
  putU16(out + 6, company);
  out[8] = (uint8_t)rssi;  // -60은 C4로 나간다. 받는 쪽은 Int8로 읽어야 한다
  // 비트 0에 신규, 비트 1~2에 신뢰도를 넣고 나머지는 0으로 뒀다
  out[9] = (isNew ? 0x01 : 0x00) | ((confidence & 0x03) << 1);
  return BLE_FRAME_LEN;
}

size_t encodeCountFrame(uint8_t* out, uint8_t seq, uint16_t total, uint16_t apple,
                        uint8_t windowSec) {
  out[0] = FRAME_COUNT;
  out[1] = seq;
  putU16(out + 2, total);
  putU16(out + 4, apple);
  out[6] = windowSec;
  return COUNT_FRAME_LEN;
}

size_t encodeStatus(uint8_t* out, uint8_t mode, int8_t threshold) {
  out[0] = PROTOCOL_VERSION;
  out[1] = mode;
  out[2] = (uint8_t)threshold;
  out[3] = FW_MAJOR;
  out[4] = FW_MINOR;
  return STATUS_LEN;
}

// ---------- 받은 값 검사 ----------
// 길이를 먼저 보고, 맞을 때만 내용을 읽었다. 빈 Write에서 data[0]을 읽으면 엉뚱한 메모리가 나온다
bool decodeLed(const uint8_t* data, size_t len, bool& on) {
  if (len != LED_LEN || data[0] > 0x01) return false;
  on = data[0] == 0x01;
  return true;
}

bool decodeServo(const uint8_t* data, size_t len, uint8_t& angle) {
  if (len != SERVO_LEN || data[0] > SERVO_MAX_ANGLE) return false;
  angle = data[0];
  return true;
}

bool decodeText(const uint8_t* data, size_t len, char out[TEXT_MAX_LEN + 1]) {
  if (len == 0 || len > TEXT_MAX_LEN) return false;
  // OLED 기본 글꼴에는 영문, 숫자, 기호만 있다. 한글(UTF-8)은 바이트가 전부 0x80 이상이라 여기서 걸린다
  for (size_t i = 0; i < len; i++) {
    if (data[i] < 0x20 || data[i] > 0x7E) return false;
  }
  for (size_t i = 0; i < len; i++) out[i] = (char)data[i];
  out[len] = '\0';
  return true;
}

bool decodeConfig(const uint8_t* data, size_t len, ConfigCommand& command) {
  if (len != CONFIG_LEN) return false;

  if (data[0] == (uint8_t)ConfigKind::Mode) {
    if (data[1] != MODE_SONAR && data[1] != MODE_BLE) return false;
    command = {ConfigKind::Mode, data[1], 0};
    return true;
  }
  if (data[0] == (uint8_t)ConfigKind::Threshold) {
    int8_t value = (int8_t)data[1];  // B0 -> -80
    if (value < THRESHOLD_MIN || value > THRESHOLD_MAX) return false;
    command = {ConfigKind::Threshold, 0, value};
    return true;
  }
  return false;  // 모르는 명령
}

// ---------- 판단 ----------
uint8_t confidenceFromSamples(uint8_t sampleCount) {
  if (sampleCount >= 6) return 2;
  if (sampleCount >= 3) return 1;
  return 0;
}

// docs/protocol.md "감지 대상 Company ID" 표와 같은 목록. 기기를 더하려면 문서를 먼저 고친다
static const uint16_t TARGET_COMPANIES[] = {
    0x01AB,  // Meta Platforms
    0x058E,  // Meta Platforms Technologies
    0x0D53,  // Luxottica (Ray-Ban Meta, Oakley Meta)
    0x03C2,  // Snap (Spectacles)
    0xFFFF,  // 테스트 비콘
};

bool isTargetCompany(uint16_t company) {
  for (uint16_t target : TARGET_COMPANIES) {
    if (target == company) return true;
  }
  return false;
}

}  // namespace proto
