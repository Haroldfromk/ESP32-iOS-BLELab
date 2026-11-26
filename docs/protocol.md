# BLE Radar 프로토콜 명세

> 상태: **초안**. 바이트 구조와 의미는 직접 결정하고 다듬는다.
> 결정이 끝난 항목은 `TODO`를 지우고, 결정 이유가 길면 `docs/decisions/`에 따로 쓴다.

## 공통
- 모든 정수는 리틀 엔디언
- 프로토콜 버전: `TODO`
- ATT MTU: `TODO` (기본 23바이트면 notify 페이로드는 최대 20바이트)

## 서비스
| 이름 | UUID |
|---|---|
| Radar Service | `TODO: 직접 생성한 128비트 UUID` |

## Characteristic
| 이름 | UUID | 속성 | 용도 |
|---|---|---|---|
| radarFrame | `TODO` | Notify | 레이더 데이터 전송 |
| config | `TODO` | Write | 모드 전환, RSSI 임계값 등 설정 |
| status | `TODO` | Read, Notify | 현재 모드, 펌웨어 버전 |

## radarFrame 패킷
첫 바이트로 종류를 구분한다.

### 초음파 프레임 (type = 0x01)
| 오프셋 | 크기 | 타입 | 내용 |
|---|---|---|---|
| 0 | 1 | UInt8 | type = 0x01 |
| 1 | 1 | UInt8 | 각도 (0~180) |
| 2 | 2 | UInt16 | 거리 (cm) |

- 측정 실패(타임아웃) 표현: `TODO`

### BLE 감지 프레임 (type = 0x02)
| 오프셋 | 크기 | 타입 | 내용 |
|---|---|---|---|
| 0 | 1 | UInt8 | type = 0x02 |
| 1 | 4 | UInt32 | 기기 식별자 (솔트 넣은 주소 해시) |
| 5 | 2 | UInt16 | 제조사 Company ID |
| 7 | 1 | Int8 | RSSI (필터링된 값, dBm) |
| 8 | 1 | UInt8 | 플래그 |

플래그 비트
| 비트 | 의미 |
|---|---|
| 0 | 신규 감지 |
| 1~2 | 신뢰도 `TODO: 각 값의 의미` |
| 3~7 | 예약 |

### 주변 기기 수 프레임 (type = 0x03)
| 오프셋 | 크기 | 타입 | 내용 |
|---|---|---|---|
| 0 | 1 | UInt8 | type = 0x03 |
| 1 | 2 | UInt16 | 시간 창 안의 전체 BLE 기기 수 |
| 3 | 2 | UInt16 | 그중 Apple(0x004C) 기기 수 |
| 5 | 1 | UInt8 | 시간 창 길이 (초) |

## config 명령
`TODO`

## status 값
`TODO`

## 결정할 것
- [ ] 시퀀스 번호(1바이트)를 넣을 것인가? (notify 누락률 측정용)
- [ ] 초음파 측정 실패 값
- [ ] 신뢰도 2비트의 의미
- [ ] 기기 제거 판단 주체 (펌웨어 / iOS / 별도 "제거" 프레임)
- [ ] 프로토콜 버전 위치
- [ ] 테스트 벡터 형식 (`docs/test-vectors/`)

## 감지 대상 Company ID (직접 검증 필요)
| ID | 제조사 | 검증 |
|---|---|---|
| 0x01AB | Meta Platforms | [ ] |
| 0x058E | Meta Platforms Technologies | [ ] |
| 0x0D53 | Luxottica (Ray-Ban Meta, Oakley Meta) | [ ] |
| 0x03C2 | Snap (Spectacles) | [ ] |
| 0xFFFF | 테스트용 (SIG 예약) | - |
