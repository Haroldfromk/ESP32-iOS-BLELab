# ESP32-iOS-BLELab

Hands-on lab for ESP32 and iOS over Bluetooth Low Energy. CoreBluetooth logic written by hand, firmware written with AI against a hand-written protocol spec, with sensor experiments, a BLE radar, and detailed troubleshooting logs.

## 첫 프로젝트: BLE Radar

ESP32와 iPhone(CoreBluetooth)으로 만드는 레이더.

- **초음파 모드**: 서보 + HC-SR04로 각도와 거리를 재는 진짜 레이더
- **BLE 모드**: 주변 BLE 광고를 스캔해서 스마트 글라스 제조사 ID를 감지하고, 신호 세기로 거리를 3단계(가까움 / 중간 / 멂)로 표시

> BLE 모드는 **방향을 알 수 없다.** 레이더 화면의 각도는 점이 겹치지 않게 배정한 값일 뿐이다. 자세한 한계는 프로젝트를 진행하면서 이 README에 정리한다.

## 상태
Phase 0 (준비) 진행 중

## 구조
| 경로 | 내용 |
|---|---|
| `firmware/` | 메인 ESP32 펌웨어 (PlatformIO) |
| `test-beacon/` | 테스트용 가짜 비콘 펌웨어 |
| `ios/` | iOS 앱 |
| `docs/protocol.md` | BLE GATT, 패킷 명세 |
| `docs/decisions/` | 설계 결정 기록 |
| `docs/troubleshooting/` | 디버깅 기록 |

## AI 사용 범위
UI(SwiftUI View), ESP32 펌웨어, 프로젝트 뼈대는 AI가 작성했다. iOS의 BLE, Parser, ViewModel 로직과 테스트, BLE 패킷의 바이트 구조(`docs/protocol.md`)는 직접 작성했다.
<!-- TODO(Phase 6): 아키텍처 다이어그램, 데모 영상, 한계 요약 -->
