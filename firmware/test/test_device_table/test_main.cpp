// 주변 기기 표 검사. 시간을 숫자로 넣어서 30초짜리 시간 창도 바로 확인한다
#include <DeviceTable.h>
#include <unity.h>

static DeviceTable table;

void setUp() { table.clear(); }
void tearDown() {}

static void test_same_device_is_counted_once() {
  TEST_ASSERT_TRUE(table.see(1, true, 0x004C, -60, 1000));
  TEST_ASSERT_FALSE(table.see(1, true, 0x004C, -62, 1100));
  table.see(2, false, 0, -70, 1200);
  TEST_ASSERT_EQUAL(2, table.countSeen(1200, 30000));
  TEST_ASSERT_EQUAL(1, table.countCompany(0x004C, 1200, 30000));
}

static void test_window_drops_old_devices() {
  table.see(1, false, 0, -60, 0);
  table.see(2, false, 0, -60, 20000);
  TEST_ASSERT_EQUAL(2, table.countSeen(30000, 30000));
  TEST_ASSERT_EQUAL(1, table.countSeen(30001, 30000));
}

static void test_average_uses_last_eight() {
  for (int i = 0; i < 8; i++) table.see(1, false, 0, -100, i);
  for (int i = 0; i < 8; i++) table.see(1, false, 0, -60, 10 + i);
  const DeviceTable::Entry* e = table.find(1);
  TEST_ASSERT_EQUAL(8, e->sampleCount);
  TEST_ASSERT_EQUAL(-60, DeviceTable::averageRssi(*e));
}

static void test_average_rounds() {
  table.see(1, false, 0, -60, 0);
  table.see(1, false, 0, -61, 1);
  table.see(1, false, 0, -61, 2);  // -60.67
  TEST_ASSERT_EQUAL(-61, DeviceTable::averageRssi(*table.find(1)));
}

static void test_comes_back_as_new_after_ten_seconds() {
  table.see(1, true, 0xFFFF, -40, 0);
  TEST_ASSERT_FALSE(table.see(1, true, 0xFFFF, -90, 10000));
  TEST_ASSERT_TRUE(table.see(1, true, 0xFFFF, -90, 20001));
  const DeviceTable::Entry* e = table.find(1);
  TEST_ASSERT_TRUE(e->isNew);
  TEST_ASSERT_EQUAL(1, e->sampleCount);  // 예전 RSSI가 평균에 섞이지 않는다
}

static void test_company_is_kept_when_missing() {
  table.see(1, true, 0x01AB, -60, 0);
  table.see(1, false, 0, -60, 10);
  TEST_ASSERT_TRUE(table.find(1)->hasCompany);
  TEST_ASSERT_EQUAL_HEX16(0x01AB, table.find(1)->company);
}

static void test_full_table_replaces_oldest() {
  for (uint32_t i = 0; i < DeviceTable::CAPACITY; i++) table.see(100 + i, false, 0, -60, i);
  table.see(9999, false, 0, -60, 5000);
  TEST_ASSERT_NULL(table.find(100));
  TEST_ASSERT_NOT_NULL(table.find(101));
  TEST_ASSERT_NOT_NULL(table.find(9999));
}

static void test_seen_slightly_after_now() {
  table.see(1, false, 0, -60, 1002);  // loop()의 now(1000)보다 2ms 뒤에 들은 광고
  TEST_ASSERT_EQUAL(1, table.countSeen(1000, 1000));
}

static void test_millis_wraparound() {
  table.see(1, false, 0, -60, 0xFFFFFF00u);
  TEST_ASSERT_EQUAL(1, table.countSeen(0x100, 1000));
  TEST_ASSERT_EQUAL(0, table.countSeen(0x1000, 1000));
}

static void test_hash_changes_with_salt() {
  const uint8_t address[6] = {1, 2, 3, 4, 5, 6};
  const uint8_t other[6] = {1, 2, 3, 4, 5, 7};
  const uint8_t saltA[8] = {1, 1, 1, 1, 1, 1, 1, 1};
  const uint8_t saltB[8] = {1, 1, 1, 1, 1, 1, 1, 2};
  TEST_ASSERT_EQUAL_HEX32(hashAddress(address, 0, saltA), hashAddress(address, 0, saltA));
  TEST_ASSERT_TRUE(hashAddress(address, 0, saltA) != hashAddress(address, 0, saltB));
  TEST_ASSERT_TRUE(hashAddress(address, 0, saltA) != hashAddress(other, 0, saltA));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_same_device_is_counted_once);
  RUN_TEST(test_window_drops_old_devices);
  RUN_TEST(test_average_uses_last_eight);
  RUN_TEST(test_average_rounds);
  RUN_TEST(test_comes_back_as_new_after_ten_seconds);
  RUN_TEST(test_company_is_kept_when_missing);
  RUN_TEST(test_full_table_replaces_oldest);
  RUN_TEST(test_seen_slightly_after_now);
  RUN_TEST(test_millis_wraparound);
  RUN_TEST(test_hash_changes_with_salt);
  return UNITY_END();
}
