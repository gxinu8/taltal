// =====================================================================
//  checkpoint — 탈탈의 두뇌: 상태 판단, 바구니 비움(세탁 시작) 감지, 세탁 타이머
//
//  대기 → (IR이 옷 감지) → 검사 중 1.5초
//     → 금속 없음 : 통과 (초록)
//     → 금속 있음 : 경고 (금속 있는 쪽 주황 + 부저)
//          → 버튼/앱 '꺼냈어요'      : 통과
//          → 앱 '괜찮아요'            : 통과 (금속 아님으로 기록)
//          → 버튼 없이 무게가 늘어남  : 미확인 경보 (빨강 깜빡임 + 경보 10초)
//          → 30초 동안 반응 없음      : 대기 (응답 없음으로 기록)
//  미확인이 남아 있으면 대기 중에도 LED가 빨갛게 천천히 깜빡이고,
//  바구니를 비울 때(세탁 시작) 한 번 더 경보가 울립니다.
// =====================================================================
#pragma once
#include <Arduino.h>

enum class State : uint8_t { Idle, Scanning, Passed, Warning, Alert };

const char* stateKey(State s);   // 앱용 영문 키: idle, scanning, passed, warning, alert
const char* stateKo(State s);    // 대기, 검사 중, 통과, 경고, 미확인

void     checkpointBegin();
void     checkpointUpdate();      // loop()마다 호출
void     checkpointRedraw();      // LED를 지금 상태로 다시 그리기

State    checkpointState();
bool     lastFoundLeft();         // 마지막 검사에서 왼쪽에 금속이 있었나
bool     lastFoundRight();
uint32_t currentWarnId();         // 경고 중인 기록 id (없으면 0)
bool     alertFromEmptying();     // 지금 미확인 경보가 '바구니 비움' 때문인지

// ---- 앱에서 오는 명령 ----
bool cmdConfirm();                // '꺼냈어요' (경고 중일 때만)
bool cmdFalseAlarm();             // '괜찮아요' (경고 중일 때만)
int  cmdResolveAll();             // 미확인 모두 '해결했어요'
void cmdAfterHistoryChange();     // 기록이 바뀐 뒤 상태 정리 (미확인이 0이면 경보 종료)
void cmdResetState();             // 초기화

// ---- 세탁 ----
struct WashStatus {
  bool     running;
  uint32_t id;
  uint16_t courseMin;
  uint32_t elapsedS;
  uint32_t remainS;
};
WashStatus washStatus();
void washStart(uint16_t courseMin);   // 앱에서 직접 시작
void washStop();
void washSetCourse(uint16_t courseMin);
