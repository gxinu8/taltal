// 테스트 1: 금속 센서 2개 (LJ12A3-4-Z/BX, 9V 전원, 1N5819 경유)
// 배선: 검정선 → 1N5819 띠 쪽, 띠 없는 쪽 → GPIO 32(왼쪽)/33(오른쪽)
//       갈색 → 9V, 파랑 → GND, 9V 건전지 −도 ESP32 GND와 연결
// 성공 기준: 열쇠를 센서 머리에 대면 센서 꼬리 빨간 LED가 켜지고 '금속!'이 뜸
// 물건별 감지 거리(열쇠, 500원, 클립, 라이터)를 표로 적어 두면 발표 자료가 돼요.
const int PIN_L = 32;
const int PIN_R = 33;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_L, INPUT_PULLUP);
  pinMode(PIN_R, INPUT_PULLUP);
}

void loop() {
  bool L = digitalRead(PIN_L) == LOW;
  bool R = digitalRead(PIN_R) == LOW;
  Serial.printf("왼쪽: %s   오른쪽: %s\n", L ? "금속!" : "-", R ? "금속!" : "-");
  delay(200);
}
