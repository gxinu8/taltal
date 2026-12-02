// 테스트 2: IR 장애물 센서 (VCC 3.3V, OUT → GPIO 27)
// 성공 기준: 센서 앞에 옷을 대면 '옷 있음'
// 모듈의 가변저항을 돌려서 3~5cm 안에서만 반응하게 맞추세요.
const int PIN_IR = 27;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_IR, INPUT_PULLUP);
}

void loop() {
  Serial.println(digitalRead(PIN_IR) == LOW ? "옷 있음" : "비어 있음");
  delay(200);
}
