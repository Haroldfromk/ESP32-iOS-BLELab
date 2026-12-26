// 주변에서 들은 BLE 기기를 적어 두는 표.
// 여기도 Arduino.h 없이 짰다. 시간은 밖에서 숫자로 넣어 주니, Mac에서 30초를 기다리지 않고 검사할 수 있다.
#pragma once

#include <stddef.h>
#include <stdint.h>

class DeviceTable {
 public:
  static constexpr size_t CAPACITY = 256;       // 이보다 많으면 제일 오래 안 보인 기기 자리에 덮어쓴다
  static constexpr uint8_t RSSI_SAMPLES = 8;    // 평균에 넣는 RSSI 개수
  static constexpr uint32_t FORGET_MS = 10000;  // 이만큼 안 보였다가 다시 보이면 "신규"로 친다

  struct Entry {
    bool used;
    uint32_t id;
    uint32_t lastSeenMs;
    bool hasCompany;
    uint16_t company;
    int8_t samples[RSSI_SAMPLES];  // 최근 RSSI. 다 차면 제일 오래된 것부터 덮어쓴다
    uint8_t sampleCount;           // 지금 들어 있는 개수 (최대 8)
    uint8_t nextSample;            // 다음에 쓸 칸
    bool isNew;                    // 아직 아이폰에 한 번도 안 보냈다
  };

  // 광고 하나를 들을 때마다 부른다. 처음 보거나 10초 넘게 안 보이다 온 기기면 true
  bool see(uint32_t id, bool hasCompany, uint16_t company, int8_t rssi, uint32_t nowMs);

  // 최근 windowMs 안에 보인 기기 수
  uint16_t countSeen(uint32_t nowMs, uint32_t windowMs) const;
  // 그중 회사 번호가 company인 기기 수
  uint16_t countCompany(uint16_t company, uint32_t nowMs, uint32_t windowMs) const;

  Entry& at(size_t index) { return entries_[index]; }
  const Entry* find(uint32_t id) const;
  void clear();

  static int8_t averageRssi(const Entry& entry);
  static bool seenWithin(const Entry& entry, uint32_t nowMs, uint32_t windowMs);

 private:
  Entry entries_[CAPACITY] = {};
  Entry& slotFor(uint32_t id, uint32_t nowMs, bool& existed);
};

// 기기 주소에 난수(솔트)를 섞어 4바이트 번호로 만든다.
// 켤 때마다 솔트가 달라서, 번호만 보고 원래 주소를 알아내거나 어제 본 기기와 이어 붙일 수 없다
uint32_t hashAddress(const uint8_t address[6], uint8_t addressType, const uint8_t salt[8]);
