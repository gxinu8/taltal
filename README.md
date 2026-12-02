# 탈탈 TALTAL

**Laundry Metal Detector · 깨끗하고 똑똑하게, 세탁 전 금속을 찾아내다.**

빨래 바구니 뚜껑(주머니 검문소)이 옷 주머니 속 금속을 찾아내고, 휴대폰 웹 앱으로 상태를 보고 조작하는 IoT 프로젝트입니다.

- 옷을 패드에 올리면 **IR 센서**가 검사를 시작하고, **금속 센서 2개**가 1.5초 동안 왼쪽·오른쪽 주머니를 살펴요.
- 결과는 **LED 스틱과 부저**로 바로 알려 주고, 바구니 밑 **로드셀**이 경고를 무시하고 넣은 옷을 잡아내요.
- **ESP32**가 Wi-Fi로 탈탈 웹 앱을 띄워서 휴대폰으로 상태·기록·세탁 진행을 보고 원격으로 조작해요.

---

## 폴더 구조

```
Taltal/
├─ README.md                    이 파일
├─ docs/
│  ├─ wiring.md                 배선표
│  └─ brand.md                  브랜드 컬러, 디자인 규칙
├─ tests/                       부품을 하나씩 확인하는 테스트 코드
│  ├─ t0_wifi_scan/             보드·업로드·Wi-Fi 확인
│  ├─ t1_metal/                 금속 센서 2개
│  ├─ t2_ir/                    IR 장애물 센서
│  ├─ t3_loadcell_calib/        로드셀 보정
│  ├─ t4_led/                   LED 스틱
│  └─ t5_buzzer_button/         부저와 버튼
└─ firmware/
   └─ taltal/                   ESP32에 올리는 본 코드 (폴더 이름 = .ino 이름)
      ├─ taltal.ino             setup()·loop(): 전체 흐름
      ├─ config.h               핀 번호, 고정 기준값
      ├─ secrets.h              핫스팟 이름·비밀번호 (여기만 고치기)
      ├─ secrets.example.h      secrets.h의 빈 양식 (GitHub에 올리는 용도)
      ├─ settings.h / .cpp      앱에서 바꾸는 설정 (전원을 꺼도 남음)
      ├─ sensors.h / .cpp       금속 센서 2개, IR, 로드셀, 버튼
      ├─ feedback.h / .cpp      LED 스틱, 부저
      ├─ checkpoint.h / .cpp    상태 판단, 바구니 비움(세탁 시작) 감지, 세탁 타이머
      ├─ history.h / .cpp       감지 기록·세탁 기록 저장
      ├─ web.h / .cpp           Wi-Fi, 웹 앱 보내기, API
      ├─ notify.h / .cpp        (선택) 텔레그램 잠금 화면 알림
      └─ data/                  탈탈 웹 앱 (ESP32 저장 공간에 올라감)
         ├─ index.html
         ├─ style.css
         ├─ app.js
         ├─ manifest.json
         └─ icon-192.png, icon-512.png
```

---

## 1. VS Code에서 웹 앱 바로 보기 (기기 없이)

1. VS Code에서 **파일 → 폴더 열기 → Taltal**을 고릅니다.
2. 오른쪽 아래에 추천 확장 **Live Server** 설치 안내가 뜨면 설치합니다.
3. VS Code 아래쪽 상태 표시줄의 **Go Live**를 누르면 브라우저에 탈탈 앱이 열립니다.
4. ESP32가 없으면 자동으로 **체험 모드**가 켜집니다. 위쪽 노란 상자의 버튼으로 "왼쪽 주머니에 열쇠", "경고 무시하고 넣기", "바구니 비우기" 같은 상황을 만들어 볼 수 있어요.

> 주소 뒤에 `?demo`를 붙이면 언제든 체험 모드로 열 수 있어요. 기기가 말썽일 때 발표용으로도 쓸 수 있습니다.

## 2. Arduino IDE 준비 (ESP32에 올리기)

코드는 VS Code에서 고치고, ESP32에 올리는 것은 Arduino IDE 2로 합니다.

1. **파일 → 기본 설정 → 추가 보드 관리자 URL**에 아래 주소를 넣습니다.
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. 보드 매니저에서 **esp32 by Espressif Systems**를 설치하고, 보드는 **ESP32 Dev Module**을 고릅니다.
3. 라이브러리 매니저에서 두 개를 설치합니다.
   - **HX711 Arduino Library** (Bogdan Necula)
   - **Adafruit NeoPixel** (Adafruit)
4. 앱 파일을 올리는 **LittleFS 업로드 플러그인**을 설치합니다 (Arduino IDE 2.2.1 이상).
   - github.com/earlephilhower/arduino-littlefs-upload 의 Releases에서 `.vsix` 파일을 받습니다.
   - `C:\Users\<사용자이름>\.arduinoIDE\plugins\` 폴더(없으면 만들기)에 넣고 Arduino IDE를 다시 켭니다.
   - Mac은 `~/.arduinoIDE/plugins/` 폴더입니다.
5. 포트가 안 보이면 USB 칩(CH9102X)용 **WCH CH343 드라이버**를 설치하고, 충전 전용이 아닌 데이터 케이블인지 확인하세요.

## 3. secrets.h에 핫스팟 정보 넣기

`firmware/taltal/secrets.h`를 열어 `WIFI_SSID`와 `WIFI_PASS`에 휴대폰 핫스팟 이름과 비밀번호를 넣습니다. (파일이 없으면 `secrets.example.h`를 복사해서 이름을 secrets.h로 바꾸세요.)

- 핫스팟은 **2.4GHz**여야 합니다. 아이폰은 개인용 핫스팟의 '호환성 최대화'를 켜고, 갤럭시는 대역을 2.4GHz로 바꾸세요.
- secrets.h는 `.gitignore`에 들어 있어서 git으로 올릴 때 빠집니다. GitHub 웹에 파일을 끌어다 올릴 때는 secrets.h를 직접 빼고 올리세요.

## 4. 펌웨어 올리기

1. Arduino IDE에서 **파일 → 열기 → firmware/taltal/taltal.ino**를 엽니다. 나머지 파일은 탭으로 같이 열립니다.
2. **업로드**를 누릅니다. 'Connecting...'에서 멈추면 보드의 **BOOT 버튼**을 누른 채 기다리세요.
3. 시리얼 모니터(115200)에 뜨는 `휴대폰 브라우저에서 열 주소: http://...`를 메모합니다.

## 5. 탈탈 앱 올리기

1. **시리얼 모니터를 닫습니다** (열려 있으면 업로드가 실패해요).
2. `Ctrl + Shift + P`(Mac은 `⌘ + Shift + P`) → **Upload LittleFS to Pico/ESP8266/ESP32**를 실행합니다.
3. `data/` 폴더의 파일이 ESP32 저장 공간에 올라갑니다. 앱 화면을 고칠 때마다 이 단계만 다시 하면 됩니다.

## 6. 휴대폰으로 열기

- 같은 핫스팟에 연결된 휴대폰 브라우저에서 4단계에서 메모한 주소를 엽니다.
- 핫스팟 연결에 실패하면 ESP32가 직접 Wi-Fi **TALTAL**(비밀번호 `taltal1234`)을 만듭니다. 휴대폰을 거기에 연결하고 `http://192.168.4.1`을 여세요.
- 브라우저 메뉴의 **홈 화면에 추가**를 누르면 앱 아이콘처럼 쓸 수 있습니다.

## 7. 무게 보정 (앱에서)

1. 켤 때는 바구니를 비워 두세요. 켜지면서 0점을 잡습니다.
2. 앱 **설정 → 무게 0점 맞추기**를 누릅니다.
3. 무게를 아는 물건(부엌 저울로 잰 물건, 없으면 뜯지 않은 500mL 생수 ≈ 510g)을 바구니에 올립니다.
4. **설정 → 무게 보정**에 그 무게를 적고 **보정하기**를 누릅니다. 보정값은 저장되어 전원을 꺼도 남습니다.

## 8. (선택) 텔레그램 잠금 화면 알림

1. 텔레그램에서 **@BotFather**에게 `/newbot`을 보내 봇을 만들고 **토큰**을 받습니다.
2. 만든 봇에게 아무 메시지나 보낸 뒤, 브라우저에서 `https://api.telegram.org/bot<토큰>/getUpdates`를 열어 `"chat":{"id": 숫자}`의 숫자(**채팅 ID**)를 찾습니다.
3. secrets.h에서 `TELEGRAM_ENABLED`를 `1`로 바꾸고 토큰과 채팅 ID를 넣은 뒤 펌웨어를 다시 올립니다.
4. 알림은 **인터넷이 되는 핫스팟에 연결되어 있을 때만** 갑니다. 앱 설정에서 받을 알림 종류와 방해금지 시간을 고를 수 있어요.

---

## 동작 규칙

| 상태 | 들어가는 조건 | 기기 LED | 부저 |
| --- | --- | --- | --- |
| 대기 | 처음 켰을 때, 검사가 끝나고 옷을 치웠을 때 | 흐린 흰색 (미확인이 남아 있으면 빨강이 천천히 깜빡) | 없음 |
| 검사 중 | IR 센서가 옷을 0.2초 이상 감지 | 파란 불빛이 흐름 (1.5초) | 없음 |
| 통과 | 금속 없음, 또는 경고 중 '꺼냈어요'·'괜찮아요' | 초록 2초 | 짧게 한 번 |
| 경고 | 금속 신호가 설정 시간(기본 0.3초) 이상 이어짐 | 금속 있는 쪽 주황, 반대쪽 초록 | 1초마다 삑 |
| 미확인 | 경고 중 버튼 없이 바구니 무게가 설정값(기본 200g) 이상 늘어남, 또는 미확인이 남은 채 바구니를 비움 | 빨강 빠르게 깜빡 | 빠른 경보 10초 |

- 경고 뒤 30초 동안 아무 반응이 없으면 '응답 없음'으로 기록하고 대기로 돌아갑니다.
- 기기 버튼: 경고 중에는 '꺼냈어요', 미확인이 남아 있을 때는 '확인했어요(모두 해결)'.
- 바구니를 비우면(500g 이상 쌓였다가 150g 아래로 2초) 세탁 시작으로 기록하고, 코스 시간이 지나면 '세탁 끝'을 알려 줍니다.
- 기록과 설정은 ESP32 내부 저장 공간(NVS)에 남아서 전원을 꺼도, 앱 파일을 다시 올려도 지워지지 않습니다.

## API (앱 ↔ 펌웨어)

| 주소 | 하는 일 |
| --- | --- |
| `GET /api/status` | 지금 상태, 센서, 바구니 무게, 미확인 수, 누적 횟수, 세탁 진행, 연결 정보 |
| `GET /api/history` | 감지 기록(최근 60개), 세탁 기록(최근 20개), 누적 횟수 |
| `GET /api/settings` | 설정값 |
| `POST /api/settings` | `metalHoldMs`, `weightJumpG`, `fullG`, `courseMin`, `nWarn`, `nUnconf`, `nFull`, `nWash`, `quietFrom`, `quietTo` |
| `POST /api/command` | `cmd` = `confirm`, `falsealarm`(+`id`), `resolve`(+`id`), `resolveall`, `item`(+`id`, `item`), `mute`, `test`, `tare`, `calibrate`(+`grams`), `reset` |
| `POST /api/wash` | `action` = `start`(+`course`), `stop`, `course`(+`course`) |

## 문제 해결

| 증상 | 해결 |
| --- | --- |
| 컴파일 오류 "secrets.h가 없어요" | 3단계: secrets.example.h를 복사해서 secrets.h로 이름 바꾸기 |
| 휴대폰에 "앱 파일이 아직 ESP32에 없어요" | 5단계: Upload LittleFS 실행 |
| Upload LittleFS가 포트 오류로 실패 | 시리얼 모니터를 닫고 다시 실행 |
| 시리얼에 "HX711을 찾지 못함" | DT 16·SCK 17 배선과 납땜 확인 (나머지 기능은 계속 동작) |
| 금속을 대도 반응 없음 | 센서 꼬리 빨간 LED부터 확인. 꺼져 있으면 9V·갈색·파란 선, 켜지는데 앱이 그대로면 다이오드 방향(띠가 센서 쪽)과 공통 GND |
| 아무것도 없는데 계속 경고 | 센서 머리 주변 1cm 안의 금속(나사, 책상 철판) 치우기, 청바지 대신 체육복·후드티로 시연 |
| 부저가 계속 울림 | 부저 모듈 VCC를 3.3V로 옮기기 |
| Wi-Fi 연결 안 됨 | 2.4GHz 핫스팟 사용. 안 되면 ESP32가 만든 TALTAL Wi-Fi로 접속 |

## 부품 (약 4만 원)

ESP32 DevKitC, 유도형 금속 근접 센서 LJ12A3-4-Z/BX ×2, IR 장애물 센서, 로드셀 5kg + HX711, WS2812B 8구 스틱, 액티브 부저 모듈, 택트 스위치, 1N5819 ×2, 브레드보드 400홀 ×2, 점퍼선(M/M, M/F), 9V 건전지 + 스냅.
