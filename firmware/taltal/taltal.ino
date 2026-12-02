/*
  탈탈 TALTAL — Laundry Metal Detector
  깨끗하고 똑똑하게, 세탁 전 금속을 찾아내다.
  ------------------------------------------------------------
  보드      : ESP32 Dev Module (Arduino IDE 2 + "esp32 by Espressif Systems")
  라이브러리: HX711 Arduino Library (Bogdan Necula), Adafruit NeoPixel (Adafruit)
  앱 파일   : 이 폴더의 data/ → "Upload LittleFS"로 ESP32에 올리기

  처음 할 일
    1) secrets.h에 휴대폰 핫스팟 이름·비밀번호 넣기 (2.4GHz)
    2) 이 스케치 업로드 → 시리얼 모니터(115200)에 뜬 주소 확인
    3) 시리얼 모니터를 닫고 Upload LittleFS 실행 (탈탈 앱 올리기)
    4) 휴대폰 브라우저에서 주소 열기 → 설정 탭에서 무게 보정

  파일 역할
    config.h      핀 번호, 고정 기준값
    settings      앱에서 바꾸는 설정 (전원을 꺼도 남음)
    sensors       금속 센서 2개, IR, 로드셀, 버튼 읽기
    feedback      LED 스틱, 부저
    checkpoint    상태 판단 (대기 → 검사 → 통과/경고 → 미확인), 세탁 감지
    history       감지·세탁 기록 저장
    web           Wi-Fi, 탈탈 앱 보내기, API
    notify        (선택) 텔레그램 알림
*/

#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "feedback.h"
#include "history.h"
#include "checkpoint.h"
#include "notify.h"
#include "web.h"

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n===== 탈탈 TALTAL 시작 =====");

  settingsLoad();     // 저장된 설정 (보정값 포함)
  feedbackBegin();    // LED, 부저
  sensorsBegin();     // 센서 (켤 때 바구니는 비워 두기)
  historyBegin();     // 저장된 기록
  webBegin();         // Wi-Fi + 앱 서버
  notifyBegin();      // 텔레그램 (secrets.h에서 켰을 때만)
  checkpointBegin();  // 대기 상태로 시작

  Serial.println("===== 준비 완료 =====");
}

void loop() {
  webUpdate();         // 휴대폰 요청 처리
  sensorsUpdate();     // 무게, 버튼
  checkpointUpdate();  // 판단 → LED·부저·기록·알림
}
