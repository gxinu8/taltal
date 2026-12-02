// 테스트 3: 로드셀 + HX711 (DT → GPIO 16, SCK → GPIO 17)
// 1) 바구니를 비우고 켜면 0점을 잡아요.
// 2) 무게를 아는 물건을 올리면 원시값이 나와요.
// 3) 보정값 = 원시값 ÷ 실제 무게(g)  예) 500g에서 210000 → 420
// 탈탈 앱에서는 설정 > 무게 보정으로 이 계산을 자동으로 해요.
// 값이 음수면 로드셀의 A+와 A− 선을 바꾸거나 음수 보정값을 그대로 써도 돼요.
#include "HX711.h"
HX711 scale;

void setup() {
  Serial.begin(115200);
  scale.begin(16, 17);
  if (!scale.wait_ready_timeout(2000)) {
    Serial.println("HX711을 찾지 못했어요. DT 16, SCK 17 배선과 납땜을 확인하세요.");
    while (true) delay(1000);
  }
  Serial.println("바구니를 비워 두세요...");
  delay(3000);
  scale.tare(20);
  Serial.println("0점 완료! 무게를 아는 물건을 올리세요.");
}

void loop() {
  Serial.println(scale.get_value(10));   // 0점 기준 원시값
  delay(500);
}
