#include "checkpoint.h"
#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "feedback.h"
#include "history.h"
#include "notify.h"

// ---- 검사 상태 ----
static State         state = State::Idle;
static unsigned long stateStart = 0;
static bool          foundL = false, foundR = false;
static unsigned long lowSinceL = 0, lowSinceR = 0;
static unsigned long irSince = 0;
static bool          needClear = false;    // 검사 뒤 옷을 치워야 다음 검사 시작
static float         weightAtWarn = 0;
static uint32_t      warnId = 0;
static bool          alertByEmpty = false;
static int           lastAnim = -1;

// ---- 바구니·세탁 ----
static bool          basketHigh = false;   // 충분히 쌓였던 적이 있나 (비움 판단용)
static float         peakG = 0;
static unsigned long belowSince = 0;
static bool          fullNotified = false;
static uint16_t      lastEmptiedG = 0;
static bool          washRunning = false;
static uint32_t      washId = 0;
static uint16_t      washCourse = 60;
static unsigned long washStartMs = 0;

const char* stateKey(State s) {
  switch (s) {
    case State::Idle:     return "idle";
    case State::Scanning: return "scanning";
    case State::Passed:   return "passed";
    case State::Warning:  return "warning";
    case State::Alert:    return "alert";
  }
  return "idle";
}

const char* stateKo(State s) {
  switch (s) {
    case State::Idle:     return "대기";
    case State::Scanning: return "검사 중";
    case State::Passed:   return "통과";
    case State::Warning:  return "경고";
    case State::Alert:    return "미확인";
  }
  return "대기";
}

static const char* sideKo(uint8_t side) {
  if (side == (SIDE_L | SIDE_R)) return "양쪽";
  return (side & SIDE_L) ? "왼쪽" : "오른쪽";
}

// ---------- LED 그리기 ----------
static void drawIdle() {
  if (historyOpenUnconfirmed() > 0) {
    bool on = (millis() / 700) % 2 == 0;      // 미확인이 남아 있으면 빨강이 천천히 깜빡
    ledFill(on ? C_ALERT : C_OFF, on ? C_ALERT : C_OFF);
  } else {
    ledFill(C_IDLE, C_IDLE);
  }
}

void checkpointRedraw() {
  switch (state) {
    case State::Idle:     drawIdle(); break;
    case State::Scanning: lastAnim = -1; break;   // 애니메이션은 update에서
    case State::Passed:   ledFill(C_PASS, C_PASS); break;
    case State::Warning:  ledFill(foundL ? C_WARN : C_PASS, foundR ? C_WARN : C_PASS); break;
    case State::Alert:    ledFill(C_ALERT, C_ALERT); break;
  }
}

static void goTo(State s) {
  state = s;
  stateStart = millis();
  buzz(false);
  lastAnim = -1;
  if (s == State::Idle) needClear = true;
  checkpointRedraw();
}

// ---------- 검사 ----------
static void startScan() {
  foundL = foundR = false;
  lowSinceL = lowSinceR = 0;
  goTo(State::Scanning);
}

// 금속 신호가 metalHoldMs 이상 이어지면 found = true
static void trackMetal(bool low, unsigned long& lowSince, bool& found) {
  if (low) {
    if (lowSince == 0) lowSince = millis();
    if (millis() - lowSince >= settings.metalHoldMs) found = true;
  } else {
    lowSince = 0;
  }
}

static void finishScan() {
  if (foundL || foundR) {
    uint8_t side = (foundL ? SIDE_L : 0) | (foundR ? SIDE_R : 0);
    warnId = historyAddEvent(side);
    weightAtWarn = weightG();
    Serial.printf("[검문] 경고: %s 주머니에 금속 (기록 #%u)\n", sideKo(side), (unsigned)warnId);
    goTo(State::Warning);
    if (settings.nWarn) {
      notifySend(String("[탈탈] ") + sideKo(side) + " 주머니에 금속이 있어요. 꺼낸 뒤 확인 버튼을 눌러 주세요.");
    }
  } else {
    historyCountPass();
    Serial.println("[검문] 통과");
    goTo(State::Passed);
    beep(80);
  }
}

static void endWarning(uint8_t status) {
  historySetStatus(warnId, status);
  Serial.printf("[검문] 경고 #%u 처리: %s\n", (unsigned)warnId, status == EV_CONFIRMED ? "꺼냈어요" : "괜찮아요");
  warnId = 0;
  goTo(State::Passed);
  beep(60);
}

// ---------- 바구니 비움 = 세탁 시작 ----------
static void startWashInternal(uint16_t course, uint16_t grams, int unc) {
  washCourse = course;
  washStartMs = millis();
  washRunning = true;
  washId = historyAddWash(course, grams, (uint8_t)min(unc, 255));
  Serial.printf("[세탁] 시작: %u분 코스, 빨래 %ug, 미확인 %d\n", course, grams, unc);
}

static void onBasketEmptied() {
  lastEmptiedG = (uint16_t)constrain(peakG, 0.0f, 60000.0f);
  basketHigh = false;
  belowSince = 0;
  fullNotified = false;
  peakG = 0;

  int unc = historyOpenUnconfirmed();
  Serial.printf("[바구니] 비움 감지 (최대 %ug, 미확인 %d)\n", lastEmptiedG, unc);
  if (!washRunning) startWashInternal(settings.courseMin, lastEmptiedG, unc);

  if (unc > 0 && state != State::Warning) {
    alertByEmpty = true;                 // 세탁기에 넣기 직전 한 번 더 경보
    goTo(State::Alert);
    if (settings.nUnconf) {
      notifySend(String("[탈탈] 확인 안 된 옷이 ") + unc + "벌 있어요. 세탁기에 넣기 전에 주머니를 확인해 주세요.");
    }
  }
}

static void monitorBasket() {
  if (!scaleReady()) return;
  float w = weightG();
  unsigned long now = millis();
  if (w > peakG) peakG = w;
  if (w >= EMPTY_FROM_G) basketHigh = true;

  if (!fullNotified && w >= settings.fullG) {
    fullNotified = true;
    Serial.printf("[바구니] 빨래량 가득: %.0fg\n", w);
    if (settings.nFull) {
      notifySend(String("[탈탈] 빨래가 ") + String(w / 1000.0f, 1) + "kg 쌓였어요. 빨래할 때가 됐어요.");
    }
  }

  if (basketHigh && w < EMPTY_TO_G) {
    if (belowSince == 0) belowSince = now;
    if (now - belowSince >= EMPTY_HOLD_MS) onBasketEmptied();
  } else {
    belowSince = 0;
  }
}

static void monitorWash() {
  if (!washRunning) return;
  if (millis() - washStartMs >= (unsigned long)washCourse * 60000UL) {
    washRunning = false;
    historyEndWash(washId, 1);
    Serial.println("[세탁] 끝");
    if (settings.nWash) notifySend("[탈탈] 세탁이 끝났어요. 빨래를 널어 주세요.");
    if (state == State::Idle) { beep(120); delay(120); beep(120); }
  }
}

// ---------- 공개 함수 ----------
void checkpointBegin() {
  goTo(State::Idle);
}

void checkpointUpdate() {
  bool btn  = buttonPressed();
  bool irOn = clothOnPad();
  unsigned long now = millis();
  unsigned long el  = now - stateStart;

  switch (state) {
    case State::Idle:
      if (!irOn) {
        needClear = false;
        irSince = 0;
      } else if (!needClear) {
        if (irSince == 0) irSince = now;
        if (now - irSince >= IR_HOLD_MS) { irSince = 0; startScan(); break; }
      }
      if (btn && historyOpenUnconfirmed() > 0) {   // 바구니를 확인했다는 뜻
        int n = historyResolveAllUnconfirmed();
        Serial.printf("[검문] 버튼으로 미확인 %d건 해결\n", n);
        beep(60);
      }
      drawIdle();
      break;

    case State::Scanning: {
      trackMetal(metalLeft(),  lowSinceL, foundL);
      trackMetal(metalRight(), lowSinceR, foundR);
      int pos = (el / 120) % NUM_LEDS;          // 파란 불빛이 흐르는 애니메이션
      if (pos != lastAnim) { lastAnim = pos; ledScanFrame(pos); }
      if (el >= SCAN_MS) finishScan();
      break;
    }

    case State::Passed:
      if (el >= PASS_SHOW_MS) goTo(State::Idle);
      break;

    case State::Warning:
      buzz((el % 1000) < 200);                  // 1초마다 '삑'
      if (btn) {
        endWarning(EV_CONFIRMED);
      } else if (scaleReady() && weightG() - weightAtWarn >= settings.weightJumpG) {
        historySetStatus(warnId, EV_UNCONFIRMED);
        Serial.printf("[검문] 미확인 투입! (기록 #%u)\n", (unsigned)warnId);
        warnId = 0;
        alertByEmpty = false;
        goTo(State::Alert);
        if (settings.nUnconf) {
          notifySend("[탈탈] 확인하지 않은 옷이 바구니에 들어갔어요. 세탁 전에 주머니를 확인해 주세요.");
        }
      } else if (el >= CONFIRM_MS) {
        historySetStatus(warnId, EV_NORESP);
        warnId = 0;
        goTo(State::Idle);
      }
      break;

    case State::Alert: {
      bool on = (el / 250) % 2 == 0;            // 빨강 빠르게 깜빡
      ledFill(on ? C_ALERT : C_OFF, on ? C_ALERT : C_OFF);
      buzz(el < ALARM_MS && (el % 200) < 100);
      if (btn) { cmdResolveAll(); break; }      // 바구니를 확인했어요
      if (el >= ALARM_MS) goTo(State::Idle);    // 소리는 멈추고, 대기 중 빨간 깜빡임으로 남김
      break;
    }
  }

  monitorBasket();
  monitorWash();
}

State    checkpointState()   { return state; }
bool     lastFoundLeft()     { return foundL; }
bool     lastFoundRight()    { return foundR; }
uint32_t currentWarnId()     { return state == State::Warning ? warnId : 0; }
bool     alertFromEmptying() { return state == State::Alert && alertByEmpty; }

bool cmdConfirm() {
  if (state != State::Warning) return false;
  endWarning(EV_CONFIRMED);
  return true;
}

bool cmdFalseAlarm() {
  if (state != State::Warning) return false;
  endWarning(EV_FALSE);
  return true;
}

int cmdResolveAll() {
  int n = historyResolveAllUnconfirmed();
  if (state == State::Alert) goTo(State::Idle);
  else checkpointRedraw();
  return n;
}

void cmdAfterHistoryChange() {
  if (state == State::Alert && historyOpenUnconfirmed() == 0) goTo(State::Idle);
  else checkpointRedraw();
}

void cmdResetState() {
  warnId = 0;
  alertByEmpty = false;
  washRunning = false;
  goTo(State::Idle);
}

WashStatus washStatus() {
  WashStatus s = { washRunning, washRunning ? washId : 0, washCourse, 0, 0 };
  if (washRunning) {
    uint32_t el = (millis() - washStartMs) / 1000;
    uint32_t total = (uint32_t)washCourse * 60;
    s.elapsedS = el;
    s.remainS = el < total ? total - el : 0;
  }
  return s;
}

void washStart(uint16_t courseMin) {
  if (washRunning) historyEndWash(washId, 2);
  startWashInternal(courseMin, lastEmptiedG, historyOpenUnconfirmed());
}

void washStop() {
  if (!washRunning) return;
  historyEndWash(washId, 2);
  washRunning = false;
  Serial.println("[세탁] 중지");
}

void washSetCourse(uint16_t courseMin) {
  washCourse = courseMin;
  if (washRunning) historySetWashCourse(washId, courseMin);
}
