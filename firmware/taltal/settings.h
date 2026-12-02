// =====================================================================
//  settings — 앱에서 바꿀 수 있고, 전원을 꺼도 남는 설정값
// =====================================================================
#pragma once
#include <Arduino.h>

struct Settings {
  float    calFactor;    // 로드셀 보정값 (앱 설정 > 무게 보정으로 자동 계산)
  uint16_t metalHoldMs;  // 금속 신호가 이만큼 이어져야 '금속 있음' (잡음 거르기)
  uint16_t weightJumpG;  // 경고 뒤 이만큼 무게가 늘면 '미확인'
  uint16_t fullG;        // 빨래가 이만큼 쌓이면 '빨래할 때' 알림
  uint16_t courseMin;    // 기본 세탁 코스 시간(분)
  bool     muted;        // 기기 부저 무음
  bool     nWarn;        // 휴대폰 알림: 금속 경고
  bool     nUnconf;      // 휴대폰 알림: 미확인 투입
  bool     nFull;        // 휴대폰 알림: 빨래량 가득
  bool     nWash;        // 휴대폰 알림: 세탁 끝
  int8_t   quietFrom;    // 방해금지 시작 시각(0~23), -1이면 사용 안 함
  int8_t   quietTo;      // 방해금지 끝 시각(0~23)
};

extern Settings settings;

void settingsLoad();
void settingsSave();
bool timeKnown();     // 인터넷 시간(NTP)을 받아 실제 시각을 아는지
bool isQuietTime();   // 지금이 방해금지 시간인지 (시각을 모르면 false)
