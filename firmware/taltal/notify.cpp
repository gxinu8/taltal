#include "notify.h"
#include "config.h"
#include "settings.h"

#if TELEGRAM_ENABLED
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

struct Msg { char text[256]; };
static QueueHandle_t queue = nullptr;

static String urlEncode(const char* s) {
  static const char* hex = "0123456789ABCDEF";
  String out;
  for (const unsigned char* p = (const unsigned char*)s; *p; ++p) {
    unsigned char c = *p;
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out += (char)c;
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}

static void sendTask(void*) {
  Msg m;
  for (;;) {
    if (xQueueReceive(queue, &m, portMAX_DELAY) != pdTRUE) continue;
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("[알림] 인터넷 연결이 없어 보내지 못함");
      continue;
    }
    WiFiClientSecure client;
    client.setInsecure();                 // 학교 과제용: 인증서 확인 생략
    HTTPClient http;
    String url = String("https://api.telegram.org/bot") + TELEGRAM_BOT_TOKEN + "/sendMessage";
    if (http.begin(client, url)) {
      http.addHeader("Content-Type", "application/x-www-form-urlencoded");
      String body = String("chat_id=") + urlEncode(TELEGRAM_CHAT_ID) + "&text=" + urlEncode(m.text);
      int code = http.POST(body);
      Serial.printf("[알림] 텔레그램 응답 %d\n", code);
      http.end();
    }
  }
}

void notifyBegin() {
  queue = xQueueCreate(6, sizeof(Msg));
  xTaskCreatePinnedToCore(sendTask, "notify", 12288, nullptr, 1, nullptr, 0);
  Serial.println("[알림] 텔레그램 알림 켜짐");
}

bool notifyEnabled() { return true; }

void notifySend(const String& text) {
  if (!queue || isQuietTime()) return;
  Msg m;
  strlcpy(m.text, text.c_str(), sizeof(m.text));
  xQueueSend(queue, &m, 0);               // 큐가 가득 차면 버림 (검사가 멈추지 않게)
}

#else   // TELEGRAM_ENABLED == 0

void notifyBegin() {}
bool notifyEnabled() { return false; }
void notifySend(const String& text) { (void)text; }

#endif
