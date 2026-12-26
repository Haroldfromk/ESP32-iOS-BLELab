#include "DeviceTable.h"

// 마지막으로 본 뒤 지난 시간. 음수가 나올 수 있게 부호 있는 수로 바꿨다.
// 광고는 다른 코어에서 시각을 적어 와서 loop()가 들고 있는 now보다 1~2ms 나중일 때가 있다.
// 부호 없이 빼면 그때 약 42억이 나와서 방금 본 기기가 "안 보임"이 된다
static int32_t ageMs(const DeviceTable::Entry& entry, uint32_t nowMs) {
  return (int32_t)(nowMs - entry.lastSeenMs);
}

bool DeviceTable::seenWithin(const Entry& entry, uint32_t nowMs, uint32_t windowMs) {
  return entry.used && ageMs(entry, nowMs) <= (int32_t)windowMs;
}

const DeviceTable::Entry* DeviceTable::find(uint32_t id) const {
  for (const Entry& e : entries_) {
    if (e.used && e.id == id) return &e;
  }
  return nullptr;
}

// 이 기기의 자리를 찾는다. 없으면 빈 자리, 빈 자리도 없으면 제일 오래 안 보인 기기의 자리를 준다
DeviceTable::Entry& DeviceTable::slotFor(uint32_t id, uint32_t nowMs, bool& existed) {
  Entry* best = &entries_[0];
  for (Entry& e : entries_) {
    if (e.used && e.id == id) {
      existed = true;
      return e;
    }
    if (!best->used) continue;  // 빈 자리를 이미 찾았다. 같은 id가 뒤에 있는지만 계속 본다
    if (!e.used || ageMs(e, nowMs) > ageMs(*best, nowMs)) best = &e;
  }
  existed = false;
  return *best;
}

bool DeviceTable::see(uint32_t id, bool hasCompany, uint16_t company, int8_t rssi,
                      uint32_t nowMs) {
  bool existed = false;
  Entry& e = slotFor(id, nowMs, existed);

  bool fresh = !existed || !seenWithin(e, nowMs, FORGET_MS);
  if (fresh) {
    e = Entry{};  // 앞 기기의 값이나 10초 전 RSSI가 섞이지 않게 통째로 비웠다
    e.used = true;
    e.id = id;
    e.isNew = true;
  }

  e.lastSeenMs = nowMs;
  // 회사 번호가 없는 광고도 가끔 섞여 온다. 한 번 알아낸 번호는 그대로 뒀다
  if (hasCompany) {
    e.hasCompany = true;
    e.company = company;
  }

  e.samples[e.nextSample] = rssi;
  e.nextSample = (e.nextSample + 1) % RSSI_SAMPLES;
  if (e.sampleCount < RSSI_SAMPLES) e.sampleCount++;
  return fresh;
}

int8_t DeviceTable::averageRssi(const Entry& entry) {
  if (entry.sampleCount == 0) return -127;
  int sum = 0;
  for (uint8_t i = 0; i < entry.sampleCount; i++) sum += entry.samples[i];
  // 정수 나눗셈은 0 쪽으로 잘린다(-60.8 -> -60). 반올림이 되게 개수의 절반을 먼저 뺐다
  return (int8_t)((sum - entry.sampleCount / 2) / entry.sampleCount);
}

uint16_t DeviceTable::countSeen(uint32_t nowMs, uint32_t windowMs) const {
  uint16_t n = 0;
  for (const Entry& e : entries_) {
    if (seenWithin(e, nowMs, windowMs)) n++;
  }
  return n;
}

uint16_t DeviceTable::countCompany(uint16_t company, uint32_t nowMs, uint32_t windowMs) const {
  uint16_t n = 0;
  for (const Entry& e : entries_) {
    if (e.hasCompany && e.company == company && seenWithin(e, nowMs, windowMs)) n++;
  }
  return n;
}

void DeviceTable::clear() {
  for (Entry& e : entries_) e = Entry{};
}

// FNV-1a: 바이트를 하나씩 XOR하고 큰 홀수를 곱해 섞는 짧은 계산.
// 비밀번호에 쓸 만큼 강하지는 않다. 여기서는 솔트가 매번 바뀌고 저장도 안 하니 이 정도로 정했다
uint32_t hashAddress(const uint8_t address[6], uint8_t addressType, const uint8_t salt[8]) {
  uint32_t h = 2166136261u;
  auto mix = [&h](uint8_t b) {
    h ^= b;
    h *= 16777619u;
  };
  for (int i = 0; i < 8; i++) mix(salt[i]);
  mix(addressType);
  for (int i = 0; i < 6; i++) mix(address[i]);
  return h;
}
