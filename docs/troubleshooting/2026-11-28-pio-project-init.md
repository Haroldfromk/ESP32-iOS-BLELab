# pio project init 이 프로젝트를 만들지 않음

## 현상
- 기대한 동작: `~/Documents/Workspace/Esp32/test/led` 에서 `pio project init` 으로 esp32dev 프로젝트(platformio.ini, src/ 등)가 만들어진다
- 실제 동작:
  1. `pio project init -d firmware --board esp32dev`
     ```
     Error: Invalid value for '--project-dir' / '-d': Directory 'firmware' does not exist.
     ```
  2. `pio project init -b --board esp32dev`
     ```
     Error: Invalid value for '-b' / '--board': `--board`. Please search for board ID using `platformio boards` command
     ```
- 재현 조건:

## 환경
- 보드: esp32dev (아직 연결 안 함)
- 도구: PlatformIO Core 6.2.0
- 실행 위치: `~/Documents/Workspace/Esp32/test/led`

## 가설과 검증
### 가설 1 (10:09) - 첫 번째 에러
- 가설: "firmware라는 경로를 기대했는데 없었음"
- 확인 방법: 에러 메시지(`Directory 'firmware' does not exist`)와 맞는지
- 결과: 메시지와 맞음. `-d`에 준 폴더가 실행 위치에 없었다

### 가설 2 (10:09) - 두 번째 시도의 의도
- 가설: "경로를 현재 터미널에서 실행하는 경로에서 사용하려고 했는데 안되었음" (`-d firmware` 대신 `-b`를 넣어 현재 폴더에 만들려고 함)
- 확인 방법: [PlatformIO docs: pio project init](https://docs.platformio.org/en/latest/core/userguide/project/cmd_init.html)에서 `-b` 옵션 확인
- 결과: "docs에도 있길래 해본건데 board를 특정할수있다고해서 해본거지". `-b`는 `--board`의 줄임말이다. 다음으로 `-b --board esp32dev`에서 `-b`가 받은 값이 무엇인지 확인한다

- 추가: `-b` 뒤에 와야 하는 건 "board id". 확인 방법을 물음 → 에러 메시지가 알려준 `pio boards` 명령으로 확인
- 결과: `pio boards esp32dev` 출력에 `esp32dev  ESP32  240MHz  4MB  320KB  Espressif ESP32 Dev Module`가 있다. board id 값 자체는 맞다
- 결과: 명령을 칸별로 끊어서 `-b` 바로 뒤 값과 에러 메시지 백틱 안 값을 비교함 → "아 이거 내가 docs를 잘못본듯 둘중에 하나만 써도되는데". `-b`와 `--board`는 같은 옵션이라 하나만 쓴다. `-b --board esp32dev`로 쓰면 `-b`가 다음 칸의 `--board`를 board id로 받아 버린다

### 가설 3 (10:12) - `-d`를 안 쓰면 어디에 만들어지나
- 가설: "그냥 디렉토리라고 되어있어서 현재 디렉토리에 만들겠지? 그건 뭐 보편적이니까"
- 확인 방법: "help 하면 나올걸?" → `pio project init --help`에서 `-d`의 기본값을 본다. help에는 `DIRECTORY`라고만 나와서 기본값이 분명하지 않음 → `-d` 없이 직접 실행하고 생긴 파일로 확인한다
- 결과 (10:14, 터미널 프롬프트 시각): `-d` 없이 보드 옵션 하나만 넣어 실행 → `test/led`의 `ls`에 `include  lib  platformio.ini  src  test`가 생김. 가설 맞음. `-d`를 빼면 현재 폴더에 만들어진다

## 참고한 문서
- [PlatformIO docs: pio project init](https://docs.platformio.org/en/latest/core/userguide/project/cmd_init.html)

## 원인
1. `-d firmware`: "존재하지않는 firmware 디렉토리에 해당 프로젝트를 시작하려니까 발생한에러". `-d`는 이미 있는 폴더만 받는다
2. `-b --board esp32dev`: "내가 docs를 잘못보고 -b와 --board 같은명령어를 중복으로 써서 발생한 에러". `-b`가 바로 다음 칸의 `--board`를 board id 값으로 읽었다

## 조치
- `test/led`에서 `-d` 없이 보드 옵션 하나만 썼다: `pio project init -b esp32dev` ("그냥 쓰기 쉽게 -b로 했지")
- 다른 폴더에 만들 때는 그 폴더가 먼저 있어야 `-d <폴더>`가 통한다

## 재발 방지
- 옵션 에러가 나면 메시지의 `'-b' / '--board'`처럼 짧은 이름과 긴 이름이 같이 나오는지 본다. 같이 나오면 같은 옵션이라 하나만 쓴다
- 에러 메시지의 콜론 뒤 값이 `pio`가 실제로 받은 값이다. 내가 넣었다고 생각한 값과 비교한다
- `-d`에 줄 폴더는 미리 만든다. 지금 폴더에 만들 거면 `-d`를 뺀다

## 메타 정보
- 시작 시각: 2026-11-28 10:08 (epoch: 1795828124)
- 종료 시각: 2026-11-28 10:17
- 걸린 시간: 약 9분 (가설별 시각은 대화 기준 어림값)
- 해결한 단계: 1단계
- AI가 도운 범위: 검증 방법 질문 (`--help`, `pio boards`, 명령을 칸별로 끊어 에러 값과 비교, `-d` 없이 실행 후 `ls`). 2단계, 3단계 없음
