// 아이폰이 붙는 쪽. 서비스 두 개를 만들고, 받은 Write와 연결 소식을 loop()로 넘긴다
#pragma once

#include <Arduino.h>
#include <Protocol.h>

namespace ble {

// 우리가 만든 characteristic. 로그에 찍을 이름과 seq를 이 번호로 찾는다
enum class Char : uint8_t { Led, Button, Servo, Text, Distance, RadarFrame, Config, Status, Count };

// loop()가 알아야 하는 일만 넘긴다
struct Event {
  enum class Type : uint8_t { Connected, Disconnected, LedSet, ServoSet, TextSet, ModeSet, ThresholdSet };
  Type type;
  int16_t value;                         // LED 0/1, 각도, 모드, 임계값
  char text[proto::TEXT_MAX_LEN + 1];    // TextSet일 때만
};

void begin(uint8_t servoAngle);

// 밀린 일을 하나 꺼낸다. 시리얼 줄(CONN, SUB, RX, ERR)도 여기서 찍는다. 없으면 false
bool nextEvent(Event& event);

bool connected();
bool subscribed(Char c);

// 다음에 보낼 seq. 연결할 때마다 0부터 센다
uint8_t nextSeq(Char c);
// 알림을 보내고 TX 줄을 찍는다. 보냈으면 seq를 하나 올린다
bool send(Char c, const uint8_t* data, size_t len);

// 레이더가 서보를 쓰는 동안 true로 둔다. 그동안 온 servo Write는 무시한다
void lockServo(bool locked);

// 지금 모드와 임계값을 구독한 앱에 알린다
void sendStatus(uint8_t mode, int8_t threshold);

}  // namespace ble
