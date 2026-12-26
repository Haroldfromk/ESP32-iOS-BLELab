// BLE로 오가는 바이트를 만들고 읽는 곳. 근거는 docs/protocol.md 하나뿐이다.
//
// Arduino.h를 일부러 안 넣었다. 그래야 ESP32 없이 Mac에서 `pio test`로 돌려 볼 수 있다.
// 여기 있는 함수들은 핀도, BLE도 모르고 숫자와 바이트만 서로 바꾼다.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace proto {

// ---------- 버전 ----------
constexpr uint8_t PROTOCOL_VERSION = 1;  // docs/protocol.md의 버전. 부팅 로그와 status에 나간다
constexpr uint8_t FW_MAJOR = 0;
constexpr uint8_t FW_MINOR = 1;

constexpr char DEVICE_NAME[] = "BLERadar";

// ---------- UUID ----------
// 앞부분은 같고 끝 네 자리만 다르게 했다. LightBlue에서 끝자리만 보고 구분하려고
constexpr char CONTROL_SERVICE[] = "27D46026-CE85-4CD7-812C-DD5EB7910000";
constexpr char PROTOCOL_VERSION_CHAR[] = "27D46026-CE85-4CD7-812C-DD5EB7910001";
constexpr char LED_CHAR[] = "27D46026-CE85-4CD7-812C-DD5EB7910002";
constexpr char BUTTON_CHAR[] = "27D46026-CE85-4CD7-812C-DD5EB7910003";
constexpr char SERVO_CHAR[] = "27D46026-CE85-4CD7-812C-DD5EB7910004";
constexpr char TEXT_CHAR[] = "27D46026-CE85-4CD7-812C-DD5EB7910005";
constexpr char DISTANCE_CHAR[] = "27D46026-CE85-4CD7-812C-DD5EB7910006";

constexpr char RADAR_SERVICE[] = "E85CA068-A297-4394-856E-1C1816E70000";
constexpr char RADAR_FRAME_CHAR[] = "E85CA068-A297-4394-856E-1C1816E70001";
constexpr char CONFIG_CHAR[] = "E85CA068-A297-4394-856E-1C1816E70002";
constexpr char STATUS_CHAR[] = "E85CA068-A297-4394-856E-1C1816E70003";

// ---------- 길이 (바이트) ----------
constexpr size_t LED_LEN = 1;
constexpr size_t BUTTON_LEN = 2;
constexpr size_t SERVO_LEN = 1;
constexpr size_t TEXT_MAX_LEN = 20;
constexpr size_t DISTANCE_LEN = 3;
constexpr size_t SONAR_FRAME_LEN = 5;
constexpr size_t BLE_FRAME_LEN = 10;
constexpr size_t COUNT_FRAME_LEN = 7;
constexpr size_t MAX_FRAME_LEN = 10;  // 위의 세 프레임 중 제일 긴 것
constexpr size_t CONFIG_LEN = 2;
constexpr size_t STATUS_LEN = 5;

// ---------- 정해진 값 ----------
constexpr uint8_t BUTTON_PRESSED = 0x01;
constexpr uint8_t SERVO_MAX_ANGLE = 180;
constexpr uint16_t DISTANCE_NONE = 0xFFFF;  // 못 쟀다. 0으로 하면 "0cm"와 구분이 안 된다

constexpr uint8_t FRAME_SONAR = 0x01;
constexpr uint8_t FRAME_BLE = 0x02;
constexpr uint8_t FRAME_COUNT = 0x03;

constexpr uint8_t MODE_SONAR = 0x00;
constexpr uint8_t MODE_BLE = 0x01;

constexpr int8_t THRESHOLD_MIN = -100;
constexpr int8_t THRESHOLD_MAX = 0;
constexpr int8_t THRESHOLD_DEFAULT = -85;

constexpr uint16_t COMPANY_APPLE = 0x004C;

// ---------- 보낼 바이트 만들기 ----------
// out에 채우고, 채운 바이트 수를 돌려준다. out은 위의 *_LEN 이상이어야 한다
size_t encodeButton(uint8_t* out, uint8_t seq, uint8_t event);
size_t encodeDistance(uint8_t* out, uint8_t seq, uint16_t cm);
size_t encodeSonarFrame(uint8_t* out, uint8_t seq, uint8_t angle, uint16_t cm);
size_t encodeBleFrame(uint8_t* out, uint8_t seq, uint32_t id, uint16_t company, int8_t rssi,
                      bool isNew, uint8_t confidence);
size_t encodeCountFrame(uint8_t* out, uint8_t seq, uint16_t total, uint16_t apple,
                        uint8_t windowSec);
size_t encodeStatus(uint8_t* out, uint8_t mode, int8_t threshold);

// ---------- 받은 바이트 읽기 ----------
// 계약에 맞으면 true를 돌려주고 값을 채운다. 틀리면 false이고 값은 건드리지 않는다
bool decodeLed(const uint8_t* data, size_t len, bool& on);
bool decodeServo(const uint8_t* data, size_t len, uint8_t& angle);
bool decodeText(const uint8_t* data, size_t len, char out[TEXT_MAX_LEN + 1]);

enum class ConfigKind : uint8_t { Mode = 0x01, Threshold = 0x02 };
struct ConfigCommand {
  ConfigKind kind;
  uint8_t mode;      // kind가 Mode일 때만 쓴다
  int8_t threshold;  // kind가 Threshold일 때만 쓴다
};
bool decodeConfig(const uint8_t* data, size_t len, ConfigCommand& command);

// ---------- 판단 ----------
uint8_t confidenceFromSamples(uint8_t sampleCount);  // RSSI 개수 -> 신뢰도 0~2
bool isTargetCompany(uint16_t company);              // 감지 대상 목록에 있는가

}  // namespace proto
