// docs/test-vectors/의 두 파일을 한 줄씩 읽어 검사한다.
// 바이트를 코드에 다시 적지 않았다. 계약이 바뀌면 벡터 파일만 고치고, 펌웨어가 따라오는지 여기서 본다.
//
// 실행: pio test -e native  (firmware 폴더에서)
#include <Protocol.h>
#include <unity.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using Bytes = std::vector<uint8_t>;
using Fields = std::map<std::string, std::string>;

struct Vector {
  std::string name;
  Bytes bytes;
  std::string expected;
};

static std::string trim(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r");
  if (a == std::string::npos) return "";
  return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}

static std::vector<Vector> load(const char* path) {
  std::ifstream file(path);
  TEST_ASSERT_TRUE_MESSAGE(file.good(), path);
  std::vector<Vector> out;
  std::string line;
  while (std::getline(file, line)) {
    if (trim(line).empty() || line[0] == '#') continue;
    size_t p1 = line.find('|'), p2 = line.find('|', p1 + 1);
    TEST_ASSERT_TRUE_MESSAGE(p2 != std::string::npos, line.c_str());
    Vector v{trim(line.substr(0, p1)), {}, line.substr(p2 + 2)};
    std::istringstream hex(line.substr(p1 + 1, p2 - p1 - 1));
    std::string two;
    while (hex >> two) v.bytes.push_back((uint8_t)strtoul(two.c_str(), nullptr, 16));
    out.push_back(v);
  }
  return out;
}

static Fields fieldsOf(const std::string& text) {
  Fields out;
  std::istringstream in(text);
  std::string pair;
  while (in >> pair) {
    size_t eq = pair.find('=');
    out[pair.substr(0, eq)] = pair.substr(eq + 1);
  }
  return out;
}

static int num(const Fields& f, const char* key) { return (int)strtoll(f.at(key).c_str(), nullptr, 10); }
static uint16_t cmOf(const Fields& f) {
  return f.at("cm") == "none" ? proto::DISTANCE_NONE : (uint16_t)num(f, "cm");
}
static bool starts(const Vector& v, const char* prefix) { return v.name.rfind(prefix, 0) == 0; }

// 보내는 쪽: 기대값의 숫자로 바이트를 만들어 hex와 똑같은지 본다
static void checkEncoded(const Vector& v, const uint8_t* out, size_t len) {
  TEST_ASSERT_EQUAL_UINT_MESSAGE(v.bytes.size(), len, v.name.c_str());
  TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(v.bytes.data(), out, len, v.name.c_str());
}

static void test_control_vectors() {
  int checked = 0;
  for (const Vector& v : load("../docs/test-vectors/control.txt")) {
    const char* name = v.name.c_str();
    bool reject = trim(v.expected) == "reject";
    uint8_t out[32];

    if (starts(v, "version_")) {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(v.bytes[0], proto::PROTOCOL_VERSION, name);
    } else if (starts(v, "led_")) {
      bool on = false;
      bool ok = proto::decodeLed(v.bytes.data(), v.bytes.size(), on);
      TEST_ASSERT_EQUAL_MESSAGE(!reject, ok, name);
      if (ok) TEST_ASSERT_EQUAL_MESSAGE(num(fieldsOf(v.expected), "on") == 1, on, name);
    } else if (starts(v, "servo_")) {
      uint8_t angle = 0;
      bool ok = proto::decodeServo(v.bytes.data(), v.bytes.size(), angle);
      TEST_ASSERT_EQUAL_MESSAGE(!reject, ok, name);
      if (ok) TEST_ASSERT_EQUAL_MESSAGE(num(fieldsOf(v.expected), "angle"), angle, name);
    } else if (starts(v, "text_")) {
      char text[proto::TEXT_MAX_LEN + 1] = "";
      bool ok = proto::decodeText(v.bytes.data(), v.bytes.size(), text);
      TEST_ASSERT_EQUAL_MESSAGE(!reject, ok, name);
      // 글자에는 빈칸이 들어갈 수 있어서 "text=" 뒤를 통째로 비교했다
      if (ok) TEST_ASSERT_EQUAL_STRING_MESSAGE(v.expected.substr(5).c_str(), text, name);
    } else if (starts(v, "button_")) {
      Fields f = fieldsOf(v.expected);
      checkEncoded(v, out, proto::encodeButton(out, num(f, "seq"), num(f, "event")));
    } else if (starts(v, "distance_")) {
      Fields f = fieldsOf(v.expected);
      checkEncoded(v, out, proto::encodeDistance(out, num(f, "seq"), cmOf(f)));
    } else {
      TEST_FAIL_MESSAGE(name);  // 모르는 이름을 조용히 넘기지 않게
    }
    checked++;
  }
  TEST_ASSERT_GREATER_THAN(0, checked);
}

static void test_radar_vectors() {
  int checked = 0;
  for (const Vector& v : load("../docs/test-vectors/radar.txt")) {
    const char* name = v.name.c_str();
    uint8_t out[32];

    if (starts(v, "config_")) {
      proto::ConfigCommand c{};
      bool ok = proto::decodeConfig(v.bytes.data(), v.bytes.size(), c);
      TEST_ASSERT_EQUAL_MESSAGE(trim(v.expected) != "reject", ok, name);
      if (ok) {
        Fields f = fieldsOf(v.expected);
        if (f.count("mode")) {
          TEST_ASSERT_TRUE_MESSAGE(c.kind == proto::ConfigKind::Mode, name);
          TEST_ASSERT_EQUAL_MESSAGE(num(f, "mode"), c.mode, name);
        } else {
          TEST_ASSERT_TRUE_MESSAGE(c.kind == proto::ConfigKind::Threshold, name);
          TEST_ASSERT_EQUAL_MESSAGE(num(f, "threshold"), c.threshold, name);
        }
      }
    } else {
      Fields f = fieldsOf(v.expected);
      size_t len = 0;
      if (starts(v, "sonar_")) {
        len = proto::encodeSonarFrame(out, num(f, "seq"), num(f, "angle"), cmOf(f));
      } else if (starts(v, "ble_")) {
        uint32_t id = (uint32_t)strtoul(f.at("id").c_str(), nullptr, 10);
        len = proto::encodeBleFrame(out, num(f, "seq"), id, num(f, "company"), num(f, "rssi"),
                                    num(f, "new") == 1, num(f, "confidence"));
      } else if (starts(v, "count_")) {
        len = proto::encodeCountFrame(out, num(f, "seq"), num(f, "total"), num(f, "apple"),
                                      num(f, "window"));
      } else if (starts(v, "status_")) {
        len = proto::encodeStatus(out, num(f, "mode"), num(f, "threshold"));
      } else {
        TEST_FAIL_MESSAGE(name);
      }
      checkEncoded(v, out, len);
    }
    checked++;
  }
  TEST_ASSERT_GREATER_THAN(0, checked);
}

static void test_confidence_steps() {
  const uint8_t expected[] = {0, 0, 0, 1, 1, 1, 2, 2, 2};  // 개수 0~8
  for (uint8_t n = 0; n <= 8; n++) TEST_ASSERT_EQUAL_UINT8(expected[n], proto::confidenceFromSamples(n));
}

static void test_target_companies() {
  for (uint16_t id : {0x01AB, 0x058E, 0x0D53, 0x03C2, 0xFFFF}) TEST_ASSERT_TRUE(proto::isTargetCompany(id));
  TEST_ASSERT_FALSE(proto::isTargetCompany(proto::COMPANY_APPLE));
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_control_vectors);
  RUN_TEST(test_radar_vectors);
  RUN_TEST(test_confidence_steps);
  RUN_TEST(test_target_companies);
  return UNITY_END();
}
