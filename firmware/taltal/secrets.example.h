// =====================================================================
//  secrets.example.h  →  이 파일을 복사해서 이름을 "secrets.h"로 바꾸세요.
//  secrets.h는 .gitignore에 들어 있어서 GitHub에 올라가지 않습니다.
//  (비밀번호·토큰이 공개 저장소에 올라가지 않게 하려는 것)
// =====================================================================
#pragma once

// ---- 1. 휴대폰 핫스팟 (반드시 2.4GHz) ----
#define WIFI_SSID "my-hotspot"
#define WIFI_PASS "12345678"

// ---- 2. 핫스팟 연결에 실패하면 ESP32가 직접 만드는 Wi-Fi ----
#define AP_SSID "TALTAL"
#define AP_PASS "taltal1234"   // 8자 이상

// ---- 3. (선택) 텔레그램 잠금 화면 알림 ----
// 사용하려면 1로 바꾸고 토큰과 채팅 ID를 넣으세요. 방법은 README.md 참고.
// 인터넷이 되는 핫스팟에 연결되어 있을 때만 알림이 갑니다.
#define TELEGRAM_ENABLED 0
#define TELEGRAM_BOT_TOKEN ""
#define TELEGRAM_CHAT_ID ""
