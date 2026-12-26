// 테스트 비콘 (Phase 4). 두 번째 ESP32에 올린다.
// 스마트 글라스가 없어도 레이더를 시험할 수 있게, 테스트용 회사 번호 0xFFFF로 광고만 계속 보낸다.
//
// 배선은 없다. USB만 꽂고, 보드에 붙어 있는 BOOT 버튼(GPIO0)을 쓴다.
//   BOOT를 누를 때마다 송신 세기가 +9 -> 0 -> -12dBm -> +9 순서로 바뀐다.
//   보드의 파란 LED(GPIO2)가 1, 2, 3번 깜빡여 몇 번째 세기인지 알려 준다. LED가 없는 보드도 있다.
//
// 광고 내용: 회사 번호 FF FF + 송신 세기 1바이트(Int8). 이름도 서비스도 없고, 연결도 안 받는다.
#include <Arduino.h>
#include <NimBLEDevice.h>

constexpr int BOOT_BUTTON_PIN = 0;  // 켜질 때 누르고 있으면 업로드 모드로 들어간다. 켜진 뒤에는 보통 버튼처럼 쓸 수 있다
constexpr int BOARD_LED_PIN = 2;
constexpr uint32_t DEBOUNCE_MS = 30;

// 광고를 0.1초마다 보낸다. 듣는 쪽이 1초에 여러 번 들어야 RSSI 평균이 빨리 모인다
constexpr uint32_t ADV_INTERVAL_MS = 100;

constexpr int8_t POWERS_DBM[] = {9, 0, -12};
constexpr int POWER_COUNT = sizeof(POWERS_DBM);
static int powerIndex = 0;

static int rawState = HIGH;
static int stableState = HIGH;
static uint32_t rawChangedMs = 0;

static void blink(int times) {
  // 비콘은 이것 말고 할 일이 없고, 광고는 다른 곳에서 돌아서 delay()를 써도 안 끊긴다
  for (int i = 0; i < times; i++) {
    digitalWrite(BOARD_LED_PIN, HIGH);
    delay(120);
    digitalWrite(BOARD_LED_PIN, LOW);
    delay(180);
  }
}

static void advertise() {
  int8_t dbm = POWERS_DBM[powerIndex];
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->stop();
  NimBLEDevice::setPower(dbm);

  // 앞 두 바이트가 회사 번호, 그 뒤가 내용
  const uint8_t payload[] = {0xFF, 0xFF, (uint8_t)dbm};
  NimBLEAdvertisementData packet;
  packet.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  packet.setManufacturerData(payload, sizeof(payload));
  adv->setAdvertisementData(packet);
  adv->setConnectableMode(BLE_GAP_CONN_MODE_NON);
  adv->setMinInterval(ADV_INTERVAL_MS * 1000 / 625);  // 단위가 0.625ms라서 바꿔 넣었다
  adv->setMaxInterval(ADV_INTERVAL_MS * 1000 / 625);

  bool ok = adv->start();
  // 실제로 들어간 세기도 같이 찍었다. 칩이 못 내는 값이면 가까운 값으로 바뀐다
  Serial.printf("[%7lu] %s company=0xFFFF power=%ddBm actual=%ddBm interval=%lums\n",
                (unsigned long)millis(), ok ? "ADV" : "ERR", dbm, NimBLEDevice::getPower(),
                (unsigned long)ADV_INTERVAL_MS);
  blink(powerIndex + 1);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  pinMode(BOARD_LED_PIN, OUTPUT);
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
  NimBLEDevice::init("");
  Serial.printf("\n[%7lu] BOOT test-beacon addr=%s\n", (unsigned long)millis(),
                NimBLEDevice::getAddress().toString().c_str());
  advertise();
}

void loop() {
  uint32_t now = millis();
  int reading = digitalRead(BOOT_BUTTON_PIN);
  if (reading != rawState) {
    rawState = reading;
    rawChangedMs = now;
  }
  if (now - rawChangedMs >= DEBOUNCE_MS && rawState != stableState) {
    stableState = rawState;
    if (stableState == LOW) {
      powerIndex = (powerIndex + 1) % POWER_COUNT;
      advertise();
    }
  }
  delay(5);
}
