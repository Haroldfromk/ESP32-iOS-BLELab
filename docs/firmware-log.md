# 펌웨어 기록

펌웨어를 넘길 때마다 아래에 이어 쓴다. 형식은 `CLAUDE.md`의 "펌웨어를 넘길 때"를 따른다.

## 2026-12-26 Phase 2~4 펌웨어 0.1 (프로토콜 1)

### 바꾼 것
- `firmware/`에 Control Service, Radar Service, 주변 BLE 듣기를 한 번에 넣었다. 단계마다 다시 올리지 않고 같은 펌웨어로 2-0부터 4-2까지 확인하려고 하나로 묶었다
- 바이트를 만들고 검사하는 코드는 `firmware/lib/Protocol/`에 따로 두었다. 보드 없이 Mac에서 테스트 벡터를 돌리려고 나눴다
- 주변 기기 표는 `firmware/lib/DeviceTable/`에 두었다. 최대 256대, RSSI는 최근 8개 평균, 10초 동안 안 보이면 새 기기로 친다
- 블루투스가 받은 일은 줄에 세워 두고 `loop()`가 하나씩 꺼내 처리하게 했다. 두 군데서 같은 부품을 움직이지 않게 하려고 그렇게 했다
- `test-beacon/`에 두 번째 ESP32용 비콘을 만들었다. BOOT 버튼을 누를 때마다 세기가 9, 0, -12 dBm으로 바뀐다

### 계약에 닿은 곳
- `docs/protocol.md`의 "제안 (Phase 2~4, 2026-12-26)" 절 전체. 아직 본문이 아니다. 해롤드가 읽고 본문으로 옮긴 뒤에 iOS를 붙인다
- GATT 표: `firmware/src/ble_peripheral.cpp:163`. 제안의 "Control Service", "Radar Service"
- 바이트 만들기: `firmware/lib/Protocol/Protocol.cpp:22`~74. 제안의 "Control Service", "Radar Service", "status"
- 받은 값 검사: `firmware/lib/Protocol/Protocol.cpp:76`~116. 제안의 "Control Service", "config"
- Write 처리: `firmware/src/ble_peripheral.cpp:104`. 제안의 "틀린 Write"

### 확인한 것
- `pio run -d firmware`: 성공. RAM 13.8%, Flash 49.2%
- `pio test -d firmware -e native`: 14개 중 14개 통과. `docs/test-vectors/control.txt`, `radar.txt`를 돌렸다
- `pio run -d test-beacon`: 성공. RAM 11.0%, Flash 44.2%

### 확인 못 한 것
보드에 올리지 않았다. 그래서 부팅 시리얼 로그 원문도 아직 없다. 처음 올린 뒤 여기에 붙인다.

```
부팅 로그 →
```

- nRF Connect와 실기기 확인은 `docs/checklists/`에 단계별로 있다 (`phase2-0.txt` ~ `phase4-2.txt`)
- 폰에 붙은 채로 주변을 들을 때 연결이 버티는지, 알림이 얼마나 빠지는지는 재 보지 않았다 (`phase4-2.txt`의 "10분 재기")

### 이해하고 넘어갈 것
단계마다 예측 질문과 "이렇게 보이면 펌웨어의 여기"를 가이드의 예측 단계에도 넣었다.

#### 2-0 BLE 첫 연결

1. 구독을 안 켠 채 버튼을 누르면 시리얼에 뭐가 찍힐까? 폰에는?
2. 0002에 `02`를 쓰면 LED는 어떻게 될까? nRF Connect에는 성공으로 보일까, 실패로 보일까? 그 뒤에 읽으면?
3. 0002에 `01 00` 두 바이트를 쓰면? 시리얼에 줄이 찍힐까?

| 보이는 것 | 볼 곳 |
|---|---|
| 스캔에 안 보이고 시리얼에 `ADV start`도 없다 | `ble_peripheral.cpp:186` |
| 붙는데 OLED가 안 바뀐다 | `main.cpp:69` |
| `RX led`는 찍히는데 LED가 그대로다 | `main.cpp:76` |
| `TX button`은 찍히는데 폰에 안 온다 | `ble_peripheral.cpp:227` |
| 버튼을 눌러도 아무 줄이 없다 | `parts.cpp:54` |

#### 2-1 iOS 앱 연결

1. 앱이 붙어 있을 때 nRF Connect로 스캔하면 BLERadar가 보일까?
2. 앱을 완전히 종료하면 시리얼에 무엇이 찍힐까?
3. 앱을 끊지 않고 보드의 USB를 뽑으면 앱은 언제 알까? EN을 눌렀을 때와 같을까?

| 보이는 것 | 볼 곳 |
|---|---|
| 앱에서만 안 보이고 시리얼에 `ADV`는 있다 | `ble_peripheral.cpp:186` |
| 끊은 뒤 다시 안 보인다 (`ADV restart`가 없다) | `ble_peripheral.cpp:299` |
| `CONN up`은 있는데 OLED가 그대로다 | `main.cpp:201` |

#### 2-2 앱으로 LED 켜기

1. 보드의 USB를 뽑은 직후에 안 받는 쓰기를 하면 앱은 무엇을 알 수 있을까?
2. 앱이 `02`를 답을 받는 쓰기로 보냈다. 앱 화면이 켜짐으로 바뀌어 있다면 무엇을 믿은 것일까?
3. nRF Connect로 LED를 켜 두고 내 앱으로 붙었다. 앱의 첫 표시는 무엇이어야 할까? 그 값은 어디서 가져올까?

| 보이는 것 | 볼 곳 |
|---|---|
| `RX led`가 안 찍힌다 | `ble_peripheral.cpp:104` |
| `RX led`는 찍히는데 LED가 그대로다 | `main.cpp:76` |
| 읽은 값이 LED와 다르다 | `ble_peripheral.cpp:38` |

#### 2-3 슬라이더로 서보

1. 간격을 줄이지 않고 슬라이더를 1초 동안 끝까지 끌면 `RX servo`가 몇 줄 찍힐까?
2. 0.1초에 한 번만 보내게 했다. 손을 뗀 순간의 값은 보내졌을까?
3. 서보 전원 모듈을 끈 채로 각도를 보내면 OLED의 SERVO 숫자는 바뀔까?

| 보이는 것 | 볼 곳 |
|---|---|
| `RX servo`는 찍히는데 서보가 안 돈다 | `main.cpp:80` |
| 각도가 비스듬히 어긋난다 | `parts.cpp:13` |
| `ERR servo … radar is using the servo` | `main.cpp:128` |
| 서보가 돌 때 `BOOT`가 다시 찍힌다 | 전원 문제. 1-4의 전원 분리를 다시 본다 |

#### 2-4 OLED로 글자 보내기

1. 시리얼의 `CONN mtu=` 숫자와 앱에서 확인한 최대 쓰기 길이는 얼마나 차이 날까?
2. 빈칸 한 개만 보내면 OLED와 시리얼은 어떻게 될까?
3. `A` 다음에 줄바꿈을 붙여 보내면 A는 보일까?

| 보이는 것 | 볼 곳 |
|---|---|
| `RX text`는 찍히는데 화면이 그대로다 | `main.cpp:84` |
| 보통 영문인데 `ERR text`가 난다 | `Protocol.cpp:90` |
| OLED가 처음부터 꺼져 있다 | `screen.cpp:23` |

#### 2-5 버튼과 거리 알림

1. 거리만 구독하고 버튼을 누르면 시리얼에는 무엇이 찍힐까?
2. 10초 동안 거리를 받으면 순번은 몇쯤일까? 1분이면?
3. 두 바이트의 순서를 거꾸로 읽는 Parser가 있다. 30cm는 몇으로 보일까?

| 보이는 것 | 볼 곳 |
|---|---|
| `SUB distance on`인데 `TX distance`가 없다 | `main.cpp:116` |
| 언제나 `FF FF`만 온다 | `parts.cpp:72` |
| hex는 맞는데 앱 숫자가 틀리다 | `Protocol.cpp:28` |
| 구독했는데 `SUB` 줄이 없다 | `ble_peripheral.cpp:95` |

#### 3 초음파 레이더 보내기

1. 서보가 도는 중에 앱이 꺼지면 서보는 어떻게 될까?
2. 슬라이더로 30도에 두고 레이더를 켰다가 껐다. 서보는 어디에 멈출까?
3. 한 프레임이 빠지면 앱 화면에서는 어떤 자리가 비어 보일까?

| 보이는 것 | 볼 곳 |
|---|---|
| 구독했는데 서보가 안 돈다 | `main.cpp:128` |
| 점이 갈 때와 올 때 서로 어긋난다 | `radar_sweep.cpp:35` |
| `ERR notify radarFrame failed`가 자주 난다 | `ble_peripheral.cpp:227` |
| 종류는 맞는데 값이 이상하다 | `Protocol.cpp:34` |

#### 4-0 테스트 비콘

1. 비콘을 폰 바로 옆에 두고 세기를 9에서 -12로 낮추면 RSSI는 몇쯤 줄까?
2. 비콘과 폰 사이를 손으로 감싸면 숫자가 어떻게 될까?
3. 가만히 둔 비콘의 RSSI는 계속 같은 숫자일까?

| 보이는 것 | 볼 곳 |
|---|---|
| `BOOT` 다음에 `ADV` 대신 `ERR`가 나온다 | `test-beacon/src/main.cpp:37` |
| 버튼을 눌러도 줄이 안 나온다 | `test-beacon/src/main.cpp:72` |
| LED만 안 깜빡인다 | 보드에 LED가 없을 수 있다. 코드는 `test-beacon/src/main.cpp:27` |

#### 4-1 주변 기기 세기

1. 아이폰 한 대를 두고 30분을 켜 두면 `SCAN new`는 한 번만 찍힐까?
2. 시간 창을 10초에서 60초로 늘리면 숫자는 어느 쪽으로 갈까? 사람이 계속 지나가는 곳이면?
3. 아무도 없는 방에서도 숫자가 0이 아니라면 무엇이 잡힌 것일까?

| 보이는 것 | 볼 곳 |
|---|---|
| `SCAN start` 다음에 `SCAN new`가 하나도 없다 | `ble_scanner.cpp:30` |
| 숫자가 계속 늘기만 한다 | `DeviceTable.cpp:70` |
| OLED와 폰의 숫자가 다르다 | `main.cpp:180` |
| BLE 모드로 바꾸면 연결이 자주 끊긴다 | `ble_scanner.cpp:10` |

#### 4-2 찾는 기기만 알리기

1. 비콘의 세기를 9에서 -12로 낮추면 평균은 바로 바뀔까, 몇 초 걸릴까?
2. 임계값을 -60으로 올리고 비콘을 멀리 두면 `SCAN target`과 `TX radarFrame` 중에 무엇이 멈출까?
3. 레이더 보드를 껐다 켜면 같은 비콘의 식별자는 같을까?

| 보이는 것 | 볼 곳 |
|---|---|
| `SCAN new`에는 있는데 `SCAN target`이 없다 | `Protocol.cpp:125` |
| `SCAN target`은 있는데 프레임이 안 온다 | `main.cpp:158` |
| 같은 기기가 계속 새로 나타난다 | `DeviceTable.cpp:36` |
| 부저가 안 울린다 | `parts.cpp:85` |
| 앱에서 RSSI가 양수로 보인다 | `Protocol.cpp:45` |
