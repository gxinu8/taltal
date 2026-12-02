// 테스트 5: 부저 모듈(VCC 3.3V, I/O → GPIO 19)과 확인 버튼(GPIO 23 ↔ GND)
// 성공 기준: 버튼을 누르는 동안만 소리가 남
// 부저 VCC를 5V에 연결하면 소리가 안 꺼지니 꼭 3.3V에 연결하세요.
const int PIN_BUZZER = 19;
const int PIN_BUTTON = 23;

void setup() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, HIGH);   // HIGH = 조용
}

void loop() {
  digitalWrite(PIN_BUZZER, digitalRead(PIN_BUTTON) == LOW ? LOW : HIGH);
}
