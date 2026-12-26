#include "ble_peripheral.h"

#include <NimBLEDevice.h>

#include "serial_log.h"

namespace ble {

static const char* const NAMES[] = {"led",      "button",     "servo",  "text",
                                    "distance", "radarFrame", "config", "status"};
constexpr size_t CHAR_COUNT = (size_t)Char::Count;

static NimBLECharacteristic* chars[CHAR_COUNT] = {};

// ---------- BLE 쪽에서 loop() 쪽으로 넘기는 줄 ----------
// NimBLE은 loop()와 다른 곳(BLE 태스크)에서 콜백을 부른다. 두 곳이 서보나 OLED를 동시에 건드리면 꼬인다.
// 그래서 콜백에서는 "무슨 일이 있었는지"만 줄에 세우고, 실제 일은 loop()가 하나씩 꺼내서 했다
struct Raw {
  enum class Type : uint8_t { Connect, Disconnect, Mtu, Params, Subscribe, Write };
  Type type;
  Char target;
  bool ok;               // Write가 계약에 맞았는가
  bool locked;           // 레이더가 서보를 쓰는 중이라 무시했는가
  uint8_t len;
  uint8_t data[proto::TEXT_MAX_LEN];
  uint16_t a, b;         // 연결: 간격, MTU / 구독: 값 / 끊김: 이유
  uint16_t handle;       // 연결일 때만. 알림을 어느 연결로 보낼지
  uint32_t ms;           // 콜백이 불린 시각. 로그에는 꺼낸 시각이 아니라 이 시각을 찍는다
};
static QueueHandle_t queue = nullptr;
static volatile uint32_t lostEvents = 0;

static void push(Raw& raw) {
  raw.ms = millis();
  if (xQueueSend(queue, &raw, 0) != pdTRUE) lostEvents = lostEvents + 1;
}

// ---------- 앱이 Read로 볼 값 ----------
// 콜백에서만 고친다. 틀린 Write가 오면 이 값으로 되돌려 놓는다
static uint8_t ledValue = 0;
static uint8_t servoValue = 90;
static uint8_t modeValue = proto::MODE_SONAR;
static int8_t thresholdValue = proto::THRESHOLD_DEFAULT;
static volatile bool servoLocked = false;

static void refreshStatusValue() {
  uint8_t buf[proto::STATUS_LEN];
  proto::encodeStatus(buf, modeValue, thresholdValue);
  chars[(size_t)Char::Status]->setValue(buf, sizeof(buf));
}

// ---------- loop() 쪽 상태 ----------
static bool isConnected = false;
static uint16_t connHandle = BLE_HS_CONN_HANDLE_NONE;
static bool subs[CHAR_COUNT] = {};
static uint8_t seqs[CHAR_COUNT] = {};

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
    Raw raw{};
    raw.type = Raw::Type::Connect;
    raw.a = info.getConnInterval();
    raw.b = info.getMTU();
    raw.handle = info.getConnHandle();
    push(raw);
  }

  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int reason) override {
    Raw raw{};
    raw.type = Raw::Type::Disconnect;
    raw.a = (uint16_t)reason;
    push(raw);
    // 광고는 advertiseOnDisconnect(true)가 이 콜백 바로 뒤에 다시 켠다
  }

  void onMTUChange(uint16_t mtu, NimBLEConnInfo&) override {
    Raw raw{};
    raw.type = Raw::Type::Mtu;
    raw.b = mtu;
    push(raw);
  }

  void onConnParamsUpdate(NimBLEConnInfo& info) override {
    Raw raw{};
    raw.type = Raw::Type::Params;
    raw.a = info.getConnInterval();
    push(raw);
  }
};

class CharCallbacks : public NimBLECharacteristicCallbacks {
 public:
  explicit CharCallbacks(Char target) : target_(target) {}

  // 앱이 구독을 켜고 끌 때. 1 = Notify 켬, 0 = 끔
  void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo&, uint16_t value) override {
    Raw raw{};
    raw.type = Raw::Type::Subscribe;
    raw.target = target_;
    raw.a = value;
    push(raw);
  }

  // 앱이 Write했을 때. 이때 characteristic 값은 이미 받은 바이트로 바뀌어 있다.
  // 계약에 맞는지 보고, 틀리면 원래 값으로 되돌렸다. 그래야 앱이 Read했을 때 진짜 상태를 본다
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    NimBLEAttValue value = c->getValue();
    Raw raw{};
    raw.type = Raw::Type::Write;
    raw.target = target_;
    raw.len = (uint8_t)min((size_t)value.size(), sizeof(raw.data));
    memcpy(raw.data, value.data(), raw.len);

    switch (target_) {
      case Char::Led: {
        bool on;
        raw.ok = proto::decodeLed(raw.data, raw.len, on);
        if (raw.ok) ledValue = on ? 1 : 0;
        c->setValue(&ledValue, 1);
        break;
      }
      case Char::Servo: {
        uint8_t angle;
        raw.locked = servoLocked;
        raw.ok = !raw.locked && proto::decodeServo(raw.data, raw.len, angle);
        if (raw.ok) servoValue = angle;
        c->setValue(&servoValue, 1);
        break;
      }
      case Char::Text: {
        char text[proto::TEXT_MAX_LEN + 1];
        raw.ok = proto::decodeText(raw.data, raw.len, text);
        break;
      }
      case Char::Config: {
        proto::ConfigCommand command;
        raw.ok = proto::decodeConfig(raw.data, raw.len, command);
        if (raw.ok && command.kind == proto::ConfigKind::Mode) modeValue = command.mode;
        if (raw.ok && command.kind == proto::ConfigKind::Threshold) thresholdValue = command.threshold;
        refreshStatusValue();
        break;
      }
      default:
        break;
    }
    push(raw);
  }

 private:
  Char target_;
};

static ServerCallbacks serverCallbacks;

static void add(NimBLEService* service, Char id, const char* uuid, uint32_t properties,
                size_t maxLen) {
  // maxLen보다 긴 Write는 NimBLE이 콜백을 부르기 전에 0x0D 오류로 돌려보낸다
  NimBLECharacteristic* c = service->createCharacteristic(uuid, properties, maxLen);
  c->setCallbacks(new CharCallbacks(id));  // 켜져 있는 내내 쓰니 지우지 않는다
  chars[(size_t)id] = c;
}

// ---------- 계약: GATT 표 (docs/protocol.md의 Control Service, Radar Service) ----------
static void buildServices(NimBLEServer* server) {
  constexpr uint32_t READ = NIMBLE_PROPERTY::READ;
  constexpr uint32_t WRITE = NIMBLE_PROPERTY::WRITE;  // 응답을 받는 Write
  constexpr uint32_t WRITE_NR = NIMBLE_PROPERTY::WRITE_NR;  // Write Without Response
  constexpr uint32_t NOTIFY = NIMBLE_PROPERTY::NOTIFY;

  NimBLEService* control = server->createService(proto::CONTROL_SERVICE);
  NimBLECharacteristic* version =
      control->createCharacteristic(proto::PROTOCOL_VERSION_CHAR, READ, 1);
  version->setValue(&proto::PROTOCOL_VERSION, 1);
  add(control, Char::Led, proto::LED_CHAR, READ | WRITE | WRITE_NR, proto::LED_LEN);
  add(control, Char::Button, proto::BUTTON_CHAR, NOTIFY, proto::BUTTON_LEN);
  add(control, Char::Servo, proto::SERVO_CHAR, READ | WRITE | WRITE_NR, proto::SERVO_LEN);
  add(control, Char::Text, proto::TEXT_CHAR, WRITE | WRITE_NR, proto::TEXT_MAX_LEN);
  add(control, Char::Distance, proto::DISTANCE_CHAR, NOTIFY, proto::DISTANCE_LEN);

  NimBLEService* radar = server->createService(proto::RADAR_SERVICE);
  add(radar, Char::RadarFrame, proto::RADAR_FRAME_CHAR, NOTIFY, proto::MAX_FRAME_LEN);
  add(radar, Char::Config, proto::CONFIG_CHAR, WRITE, proto::CONFIG_LEN);
  add(radar, Char::Status, proto::STATUS_CHAR, READ | NOTIFY, proto::STATUS_LEN);
}

static void startAdvertising() {
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();

  // 광고 패킷(31바이트)에는 Control Service UUID만 실었다. 앱이 이 UUID로 찾는다
  NimBLEAdvertisementData packet;
  packet.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  packet.setCompleteServices(NimBLEUUID(proto::CONTROL_SERVICE));
  adv->setAdvertisementData(packet);

  // 이름은 앱이 "더 있어?" 하고 물을 때 주는 scan response로 뺐다
  NimBLEAdvertisementData response;
  response.setName(proto::DEVICE_NAME);
  adv->setScanResponseData(response);
  adv->enableScanResponse(true);

  if (adv->start()) LOG("ADV", "start name=%s", proto::DEVICE_NAME);
  else LOG("ERR", "advertising start failed");
}

void begin(uint8_t servoAngle) {
  servoValue = servoAngle;
  queue = xQueueCreate(64, sizeof(Raw));

  NimBLEDevice::init(proto::DEVICE_NAME);
  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(&serverCallbacks, false);
  server->advertiseOnDisconnect(true);
  buildServices(server);

  chars[(size_t)Char::Led]->setValue(&ledValue, 1);
  chars[(size_t)Char::Servo]->setValue(&servoValue, 1);
  refreshStatusValue();
  server->start();
  startAdvertising();
}

bool connected() { return isConnected; }
bool subscribed(Char c) { return isConnected && subs[(size_t)c]; }
uint8_t nextSeq(Char c) { return seqs[(size_t)c]; }
void lockServo(bool locked) { servoLocked = locked; }

bool send(Char c, const uint8_t* data, size_t len) {
  if (!subscribed(c)) return false;
  size_t i = (size_t)c;
  // 보낼 바이트를 직접 넘겼다. characteristic에 저장된 값은 안 바뀐다
  if (!chars[i]->notify(data, len, connHandle)) {
    LOG("ERR", "notify %s failed", NAMES[i]);
    return false;
  }
  if (c == Char::Status) {
    LOG("TX", "%s len=%u hex=%s", NAMES[i], (unsigned)len, hexText(data, len).c_str());
  } else {
    LOG("TX", "%s seq=%u len=%u hex=%s", NAMES[i], seqs[i], (unsigned)len,
        hexText(data, len).c_str());
    seqs[i]++;  // uint8_t라서 255 다음은 저절로 0
  }
  return true;
}

void sendStatus(uint8_t mode, int8_t threshold) {
  uint8_t buf[proto::STATUS_LEN];
  send(Char::Status, buf, proto::encodeStatus(buf, mode, threshold));
}

static void logWrite(const Raw& raw) {
  const char* name = NAMES[(size_t)raw.target];
  String hex = hexText(raw.data, raw.len);
  if (raw.ok) logAt(raw.ms, "RX", "%s len=%u hex=%s", name, raw.len, hex.c_str());
  else logAt(raw.ms, "ERR", "%s len=%u hex=%s ignored (%s)", name, raw.len, hex.c_str(),
             raw.locked ? "radar is using the servo" : "bad length or value");
}

// 계약에 맞는 Write를 loop()가 쓸 모양으로 바꾼다
static void toEvent(const Raw& raw, Event& event) {
  event.value = raw.data[0];
  switch (raw.target) {
    case Char::Led:   event.type = Event::Type::LedSet; break;
    case Char::Servo: event.type = Event::Type::ServoSet; break;
    case Char::Text:
      event.type = Event::Type::TextSet;
      proto::decodeText(raw.data, raw.len, event.text);
      break;
    default: {
      proto::ConfigCommand command;
      proto::decodeConfig(raw.data, raw.len, command);
      bool isMode = command.kind == proto::ConfigKind::Mode;
      event.type = isMode ? Event::Type::ModeSet : Event::Type::ThresholdSet;
      event.value = isMode ? command.mode : command.threshold;
      break;
    }
  }
}

bool nextEvent(Event& event) {
  if (lostEvents > 0) {
    LOG("ERR", "event queue full, lost=%lu", (unsigned long)lostEvents);
    lostEvents = 0;
  }

  Raw raw;
  // 로그만 찍고 끝나는 일도 있어서, loop()에 넘길 것이 나올 때까지 계속 꺼낸다
  while (xQueueReceive(queue, &raw, 0) == pdTRUE) {
    event = Event{};
    switch (raw.type) {
      case Raw::Type::Connect:
        isConnected = true;
        connHandle = raw.handle;
        memset(subs, 0, sizeof(subs));
        memset(seqs, 0, sizeof(seqs));  // 계약: seq는 연결할 때마다 0부터
        logAt(raw.ms, "CONN", "up interval=%.2fms mtu=%u", raw.a * 1.25, raw.b);
        event.type = Event::Type::Connected;
        return true;

      case Raw::Type::Disconnect:
        isConnected = false;
        memset(subs, 0, sizeof(subs));
        logAt(raw.ms, "CONN", "down reason=0x%02X", raw.a & 0xFF);
        logAt(raw.ms, "ADV", "restart name=%s", proto::DEVICE_NAME);
        event.type = Event::Type::Disconnected;
        return true;

      case Raw::Type::Mtu:
        logAt(raw.ms, "CONN", "mtu=%u", raw.b);
        break;

      case Raw::Type::Params:
        logAt(raw.ms, "CONN", "interval=%.2fms", raw.a * 1.25);
        break;

      case Raw::Type::Subscribe:
        subs[(size_t)raw.target] = raw.a != 0;
        logAt(raw.ms, "SUB", "%s %s", NAMES[(size_t)raw.target], raw.a ? "on" : "off");
        break;

      case Raw::Type::Write:
        logWrite(raw);
        if (!raw.ok) break;
        toEvent(raw, event);
        return true;
    }
  }
  return false;
}

}  // namespace ble
