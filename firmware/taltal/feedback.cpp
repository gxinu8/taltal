#include "feedback.h"
#include "config.h"
#include "settings.h"
#include <Adafruit_NeoPixel.h>

static Adafruit_NeoPixel strip(NUM_LEDS, PIN_LED, NEO_GRB + NEO_KHZ800);
static const uint32_t NONE = 0xFFFFFFFF;   // '아직 안 그림' 표시
static uint32_t curL = NONE, curR = NONE;

void feedbackBegin() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, HIGH);   // LOW 트리거 부저: HIGH = 조용
  strip.begin();
  strip.setBrightness(LED_BRIGHTNESS);
  strip.clear();
  strip.show();
}

void ledFill(uint32_t left, uint32_t right) {
  if (left == curL && right == curR) return;   // 같은 색이면 다시 그리지 않음
  curL = left;
  curR = right;
  for (int i = 0; i < NUM_LEDS; i++) {
    strip.setPixelColor(i, i < NUM_LEDS / 2 ? left : right);
  }
  strip.show();
}

void ledScanFrame(int pos) {
  strip.clear();
  strip.setPixelColor(pos % NUM_LEDS, C_SCAN);
  strip.show();
  curL = curR = NONE;
}

void buzz(bool on) {
  bool allowed = !settings.muted && !isQuietTime();
  digitalWrite(PIN_BUZZER, (on && allowed) ? LOW : HIGH);
}

void beep(unsigned int ms) {
  buzz(true);
  delay(ms);
  buzz(false);
}

void testPattern() {
  for (int k = 0; k < 3; k++) {
    ledFill(C_ALERT, C_SCAN);
    digitalWrite(PIN_BUZZER, LOW);
    delay(150);
    ledFill(C_SCAN, C_ALERT);
    digitalWrite(PIN_BUZZER, HIGH);
    delay(250);
  }
  curL = curR = NONE;   // 다음 상태 그림을 강제로 다시 그리게
}
