// 테스트 4: WS2812B 8구 스틱 (+5V → ESP32 5V 핀, DIN → GPIO 18)
// 성공 기준: 왼쪽 4칸 주황(경고), 오른쪽 4칸 초록(통과)
// 좌우가 반대면 스틱을 돌려서 다는 방향을 정하세요.
#include <Adafruit_NeoPixel.h>
Adafruit_NeoPixel strip(8, 18, NEO_GRB + NEO_KHZ800);

void setup() {
  strip.begin();
  strip.setBrightness(60);
  for (int i = 0; i < 8; i++) {
    strip.setPixelColor(i, i < 4 ? strip.Color(255, 120, 0) : strip.Color(0, 200, 40));
  }
  strip.show();
}

void loop() {}
