#include "sensors.h"
#include "config.h"
#include "settings.h"
#include "HX711.h"

static HX711 scale;
static bool  hxOk = false;
static float weight = 0;

static int           btnLast = HIGH;
static unsigned long btnChangeMs = 0;
static bool          btnFlag = false;

void sensorsBegin() {
  pinMode(PIN_METAL_L, INPUT_PULLUP);
  pinMode(PIN_METAL_R, INPUT_PULLUP);
  pinMode(PIN_IR, INPUT_PULLUP);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  scale.begin(PIN_HX_DT, PIN_HX_SCK);
  if (scale.wait_ready_timeout(1000)) {
    scale.set_scale(settings.calFactor);
    scale.tare(10);                 // 켤 때 바구니는 비워 두기
    hxOk = true;
    Serial.println("[센서] 로드셀 준비 완료");
  } else {
    Serial.println("[센서] HX711을 찾지 못함 — 무게 기능 없이 실행 (DT 16, SCK 17 배선 확인)");
  }
}

void sensorsUpdate() {
  // 무게: HX711이 새 값을 준비했을 때만 읽어서 loop가 멈추지 않게 함
  if (hxOk && scale.is_ready()) {
    float w = scale.get_units(1);
    weight = weight * 0.7f + w * 0.3f;   // 값 흔들림 줄이기
  }

  // 버튼: 50ms 이내의 떨림은 무시하고, 눌리는 순간만 기록
  int now = digitalRead(PIN_BUTTON);
  if (now != btnLast && millis() - btnChangeMs > 50) {
    btnChangeMs = millis();
    btnLast = now;
    if (now == LOW) btnFlag = true;
  }
}

bool metalLeft()  { return digitalRead(PIN_METAL_L) == LOW; }
bool metalRight() { return digitalRead(PIN_METAL_R) == LOW; }
bool clothOnPad() { return digitalRead(PIN_IR) == LOW; }

bool buttonPressed() {
  bool f = btnFlag;
  btnFlag = false;
  return f;
}

bool  scaleReady() { return hxOk; }
float weightG()    { return weight; }

void scaleTare() {
  if (!hxOk) return;
  scale.tare(10);
  weight = 0;
}

bool scaleCalibrate(float knownG) {
  if (!hxOk || knownG < 50) return false;
  float raw = scale.get_value(10);          // 0점 기준 원시값 (약 1초)
  if (fabsf(raw) < 1000) return false;      // 아무것도 안 올라간 것으로 보임
  float factor = raw / knownG;
  scale.set_scale(factor);
  settings.calFactor = factor;
  settingsSave();
  weight = knownG;
  Serial.printf("[센서] 보정 완료: CAL_FACTOR = %.2f\n", factor);
  return true;
}
