#include "ble_scanner.h"

#include <NimBLEDevice.h>
#include <Protocol.h>

#include "serial_log.h"

namespace ble_scanner {

// 100ms마다 50ms 동안 듣는다. 안테나가 하나라서, 계속 듣기만 하면 아이폰과의 연결이 밀린다
constexpr uint16_t SCAN_INTERVAL_MS = 100;
constexpr uint16_t SCAN_WINDOW_MS = 50;

// 광고 하나에서 필요한 것만 옮겨 담는다. 이름은 개인정보가 섞여 있을 수 있어 담지 않았다
struct Heard {
  uint8_t address[6];
  uint8_t addressType;
  int8_t rssi;
  bool hasCompany;
  uint16_t company;
  char service[37];  // 첫 번째 Service UUID. 없으면 빈 글자
  uint32_t ms;
};
static QueueHandle_t queue = nullptr;
static volatile uint32_t lost = 0;
static bool isRunning = false;
static uint8_t salt[8];
static DeviceTable devices;

class ScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* device) override {
    Heard heard{};
    NimBLEAddress address = device->getAddress();
    memcpy(heard.address, address.getVal(), 6);
    heard.addressType = device->getAddressType();
    heard.rssi = device->getRSSI();
    heard.ms = millis();

    if (device->haveManufacturerData()) {
      std::string data = device->getManufacturerData();
      // 앞 두 바이트가 회사 번호. 여기도 작은 자리가 먼저 온다 (Apple 0x004C -> 4C 00)
      if (data.size() >= 2) {
        heard.hasCompany = true;
        heard.company = (uint8_t)data[0] | ((uint8_t)data[1] << 8);
      }
    }
    if (device->haveServiceUUID()) {
      strlcpy(heard.service, device->getServiceUUID(0).toString().c_str(), sizeof(heard.service));
    }
    if (xQueueSend(queue, &heard, 0) != pdTRUE) lost = lost + 1;
  }
};
static ScanCallbacks callbacks;

void begin() {
  queue = xQueueCreate(64, sizeof(Heard));
  esp_fill_random(salt, sizeof(salt));  // 켤 때마다 새로 뽑고 어디에도 저장하지 않는다

  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&callbacks, true);  // true: 같은 기기의 광고도 매번 받는다 (RSSI 평균용)
  scan->setActiveScan(false);                // 상대에게 추가 정보를 묻지 않는다
  scan->setInterval(SCAN_INTERVAL_MS);
  scan->setWindow(SCAN_WINDOW_MS);
  scan->setMaxResults(0);                    // 결과를 라이브러리가 쌓지 않게. 표는 따로 있다
}

void start() {
  devices.clear();
  isRunning = NimBLEDevice::getScan()->start(0, false);  // 0 = 멈추라고 할 때까지
  if (isRunning) LOG("SCAN", "start window=%us", COUNT_WINDOW_SEC);
  else LOG("ERR", "scan start failed");
}

void stop() {
  NimBLEDevice::getScan()->stop();
  isRunning = false;
  xQueueReset(queue);
  LOG("SCAN", "stop");
}

bool running() { return isRunning; }
DeviceTable& table() { return devices; }

static void logNewDevice(const Heard& h, uint32_t id) {
  char company[8] = "none";
  if (h.hasCompany) snprintf(company, sizeof(company), "0x%04X", h.company);
  // 주소 앞 세 바이트를 가렸다. 이 로그가 블로그나 저장소에 그대로 올라갈 수 있어서
  logAt(h.ms, "SCAN", "new id=%08lX addr=XX:XX:XX:%02X:%02X:%02X rssi=%d company=%s service=%s",
        (unsigned long)id, h.address[2], h.address[1], h.address[0], h.rssi, company,
        h.service[0] ? h.service : "none");
}

void update(uint32_t nowMs) {
  Heard heard;
  while (isRunning && xQueueReceive(queue, &heard, 0) == pdTRUE) {
    uint32_t id = hashAddress(heard.address, heard.addressType, salt);
    if (devices.see(id, heard.hasCompany, heard.company, heard.rssi, heard.ms)) {
      logNewDevice(heard, id);
    }
  }
  if (lost > 0) {
    LOG("ERR", "scan queue full, lost=%lu", (unsigned long)lost);
    lost = 0;
  }
}

}  // namespace ble_scanner
