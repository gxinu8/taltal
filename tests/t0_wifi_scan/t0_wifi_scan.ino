// 테스트 0: 보드·업로드·Wi-Fi가 정상인지 확인
// 성공 기준: 시리얼 모니터(115200)에 주변 Wi-Fi 이름이 뜸
// 업로드가 'Connecting...'에서 멈추면 보드의 BOOT 버튼을 누른 채 기다리기
#include <WiFi.h>

void setup() {
  Serial.begin(115200);
  delay(500);
  WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();
  Serial.printf("주변 Wi-Fi %d개\n", n);
  for (int i = 0; i < n; i++) {
    Serial.printf("%2d) %s (%d dBm)\n", i + 1, WiFi.SSID(i).c_str(), WiFi.RSSI(i));
  }
}

void loop() {}
