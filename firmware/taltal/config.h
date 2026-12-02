// =====================================================================
//  config.h — 핀 번호와 고정 기준값
//  배선을 다르게 했다면 이 파일의 핀 번호만 고치면 됩니다.
//  앱에서 바꿀 수 있는 값(판정 기준, 알림 등)은 settings.cpp의 기본값을 보세요.
// =====================================================================
#pragma once
#include <Arduino.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "secrets.h가 없어요. secrets.example.h를 복사해서 secrets.h로 이름을 바꾸고 Wi-Fi 정보를 넣으세요."
#endif

// ---- 핀 (ESP32 DevKitC) ----
constexpr int PIN_METAL_L = 32;  // 금속 센서 왼쪽 검정선 (1N5819 경유, INPUT_PULLUP)
constexpr int PIN_METAL_R = 33;  // 금속 센서 오른쪽 검정선 (1N5819 경유, INPUT_PULLUP)
constexpr int PIN_IR      = 27;  // IR 장애물 센서 OUT (옷이 있으면 LOW)
constexpr int PIN_HX_DT   = 16;  // HX711 DT
constexpr int PIN_HX_SCK  = 17;  // HX711 SCK
constexpr int PIN_LED     = 18;  // WS2812B DIN
constexpr int PIN_BUZZER  = 19;  // 부저 모듈 I/O (LOW일 때 울림, VCC는 3.3V)
constexpr int PIN_BUTTON  = 23;  // 확인 버튼 (반대쪽 다리는 GND)

// ---- LED ----
constexpr int     NUM_LEDS       = 8;   // 0~3번 = 왼쪽, 4~7번 = 오른쪽
constexpr uint8_t LED_BRIGHTNESS = 60;  // 너무 밝으면 USB 전류가 모자람

// ---- 시간 기준 (ms) ----
constexpr unsigned long IR_HOLD_MS    = 200;    // 옷이 이만큼 머물러야 검사 시작
constexpr unsigned long SCAN_MS       = 1500;   // 검사 시간
constexpr unsigned long PASS_SHOW_MS  = 2000;   // 통과(초록) 표시 시간
constexpr unsigned long CONFIRM_MS    = 30000;  // 경고 뒤 확인을 기다리는 시간
constexpr unsigned long ALARM_MS      = 10000;  // 미확인 경보음 최대 시간

// ---- 바구니 비움(= 세탁 시작) 감지 ----
constexpr float         EMPTY_FROM_G  = 500;    // 이 무게 이상 쌓였던 바구니가
constexpr float         EMPTY_TO_G    = 150;    // 이 아래로
constexpr unsigned long EMPTY_HOLD_MS = 2000;   // 2초 넘게 내려가면 '비웠다'로 판단

// ---- 기록 개수 (ESP32 내부 저장 공간 NVS에 저장, 전원을 꺼도 남음) ----
constexpr int MAX_EVENTS = 60;   // 금속 감지 기록
constexpr int MAX_WASHES = 20;   // 세탁 기록

// ---- 시간대 (한국 UTC+9) ----
constexpr long GMT_OFFSET_SEC = 9L * 3600L;
