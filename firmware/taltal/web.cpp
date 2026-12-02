#include "web.h"
#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "feedback.h"
#include "history.h"
#include "checkpoint.h"
#include "notify.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <time.h>

static WebServer server(80);
static bool staMode = false;
static bool fsOk = false;

// data/ 폴더(탈탈 앱)를 아직 ESP32에 올리지 않았을 때 보여 주는 안내 화면
static const char FALLBACK_PAGE[] = R"rawliteral(<!DOCTYPE html>
<html lang="ko"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>탈탈</title></head>
<body style="font-family:sans-serif;background:#F4F8F6;color:#193B50;padding:20px;line-height:1.6">
<h2 style="color:#193B50">탈탈 기기는 잘 켜졌어요</h2>
<p>하지만 탈탈 앱 파일(data 폴더)이 아직 ESP32에 없어요.<br>
Arduino IDE에서 <b>Ctrl+Shift+P → Upload LittleFS to Pico/ESP8266/ESP32</b>를 실행해 주세요.<br>
(시리얼 모니터는 닫고 실행해야 해요)</p>
<p>지금 상태:</p><pre id="s" style="background:#fff;padding:12px;border-radius:8px;white-space:pre-wrap"></pre>
<script>setInterval(()=>fetch('/api/status').then(r=>r.text()).then(t=>document.getElementById('s').textContent=t),1000)</script>
</body></html>)rawliteral";

// ---------- 도우미 ----------
static const char* boolStr(bool b) { return b ? "true" : "false"; }

static void sendJson(const String& j, int code = 200) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json; charset=utf-8", j);
}

static void sendOk(const char* msg = nullptr) {
  String j = "{\"ok\":true";
  if (msg) { j += ",\"msg\":\""; j += msg; j += '"'; }
  j += '}';
  sendJson(j);
}

static void sendErr(const char* msg) {
  String j = "{\"ok\":false,\"msg\":\"";
  j += msg;
  j += "\"}";
  sendJson(j, 400);
}

static long argLong(const char* name, long def) {
  if (!server.hasArg(name)) return def;
  return server.arg(name).toInt();
}

static bool argBool(const char* name) {
  String v = server.arg(name);
  return v == "1" || v == "true" || v == "on";
}

static const char* contentType(const String& path) {
  if (path.endsWith(".html")) return "text/html; charset=utf-8";
  if (path.endsWith(".css"))  return "text/css; charset=utf-8";
  if (path.endsWith(".js"))   return "application/javascript; charset=utf-8";
  if (path.endsWith(".json") || path.endsWith(".webmanifest")) return "application/manifest+json";
  if (path.endsWith(".png"))  return "image/png";
  if (path.endsWith(".svg"))  return "image/svg+xml";
  if (path.endsWith(".ico"))  return "image/x-icon";
  return "text/plain; charset=utf-8";
}

// ---------- 화면 파일 ----------
static void handleRoot() {
  if (fsOk && LittleFS.exists("/index.html")) {
    File f = LittleFS.open("/index.html", "r");
    server.sendHeader("Cache-Control", "no-cache");
    server.streamFile(f, "text/html; charset=utf-8");
    f.close();
  } else {
    server.send(200, "text/html; charset=utf-8", FALLBACK_PAGE);
  }
}

static void handleFile() {
  String path = server.uri();
  if (fsOk && path.length() > 1 && LittleFS.exists(path)) {
    File f = LittleFS.open(path, "r");
    server.sendHeader("Cache-Control", "no-cache");
    server.streamFile(f, contentType(path));
    f.close();
    return;
  }
  server.send(404, "text/plain; charset=utf-8", String("없는 주소예요: ") + path);
}

// ---------- API ----------
static void handleStatus() {
  State s = checkpointState();
  WashStatus ws = washStatus();
  const Counts& c = historyCounts();

  String j;
  j.reserve(800);
  j += "{\"state\":\"";      j += stateKey(s);
  j += "\",\"stateKo\":\"";  j += stateKo(s);
  j += "\",\"metalL\":";     j += boolStr(metalLeft());
  j += ",\"metalR\":";       j += boolStr(metalRight());
  j += ",\"ir\":";           j += boolStr(clothOnPad());
  j += ",\"foundL\":";       j += boolStr(lastFoundLeft());
  j += ",\"foundR\":";       j += boolStr(lastFoundRight());
  j += ",\"warnId\":";       j += currentWarnId();
  j += ",\"alertByEmpty\":"; j += boolStr(alertFromEmptying());
  j += ",\"hx\":";           j += boolStr(scaleReady());
  j += ",\"weight\":";       j += String(scaleReady() ? weightG() : 0.0f, 0);
  j += ",\"fullG\":";        j += (int)settings.fullG;
  j += ",\"unconfirmed\":";  j += historyOpenUnconfirmed();
  j += ",\"counts\":{\"pass\":"; j += c.pass;
  j += ",\"warn\":";         j += c.warn;
  j += ",\"unconfirmed\":";  j += c.unconfirmed;
  j += "},\"muted\":";       j += boolStr(settings.muted);
  j += ",\"quiet\":";        j += boolStr(isQuietTime());
  j += ",\"wash\":{\"running\":"; j += boolStr(ws.running);
  j += ",\"id\":";           j += ws.id;
  j += ",\"course\":";       j += (int)ws.courseMin;
  j += ",\"elapsed\":";      j += ws.elapsedS;
  j += ",\"remain\":";       j += ws.remainS;
  j += "},\"net\":{\"mode\":\""; j += staMode ? "sta" : "ap";
  j += "\",\"online\":";     j += boolStr(webOnline());
  j += ",\"address\":\"";    j += webAddress();
  j += "\"},\"time\":";      j += (uint32_t)(timeKnown() ? time(nullptr) : 0);
  j += ",\"up\":";           j += (uint32_t)(millis() / 1000);
  j += ",\"boot\":";         j += (uint32_t)(historyBootNo() & 0xFF);
  j += ",\"telegram\":";     j += boolStr(notifyEnabled());
  j += '}';
  sendJson(j);
}

static void handleHistory() {
  sendJson(historyJson());
}

static void handleGetSettings() {
  String j;
  j.reserve(400);
  j += "{\"metalHoldMs\":"; j += (int)settings.metalHoldMs;
  j += ",\"weightJumpG\":";  j += (int)settings.weightJumpG;
  j += ",\"fullG\":";        j += (int)settings.fullG;
  j += ",\"courseMin\":";    j += (int)settings.courseMin;
  j += ",\"muted\":";        j += boolStr(settings.muted);
  j += ",\"nWarn\":";        j += boolStr(settings.nWarn);
  j += ",\"nUnconf\":";      j += boolStr(settings.nUnconf);
  j += ",\"nFull\":";        j += boolStr(settings.nFull);
  j += ",\"nWash\":";        j += boolStr(settings.nWash);
  j += ",\"quietFrom\":";    j += (int)settings.quietFrom;
  j += ",\"quietTo\":";      j += (int)settings.quietTo;
  j += ",\"calFactor\":";    j += String(settings.calFactor, 2);
  j += ",\"telegram\":";     j += boolStr(notifyEnabled());
  j += ",\"hx\":";           j += boolStr(scaleReady());
  j += ",\"mode\":\"";       j += staMode ? "sta" : "ap";
  j += "\",\"address\":\"";  j += webAddress();
  j += "\"}";
  sendJson(j);
}

static void handleSetSettings() {
  if (server.hasArg("metalHoldMs")) settings.metalHoldMs = constrain(argLong("metalHoldMs", 300), 50, 1000);
  if (server.hasArg("weightJumpG")) settings.weightJumpG = constrain(argLong("weightJumpG", 200), 50, 3000);
  if (server.hasArg("fullG"))       settings.fullG       = constrain(argLong("fullG", 3000), 500, 5000);
  if (server.hasArg("courseMin"))   settings.courseMin   = constrain(argLong("courseMin", 60), 10, 240);
  if (server.hasArg("nWarn"))       settings.nWarn   = argBool("nWarn");
  if (server.hasArg("nUnconf"))     settings.nUnconf = argBool("nUnconf");
  if (server.hasArg("nFull"))       settings.nFull   = argBool("nFull");
  if (server.hasArg("nWash"))       settings.nWash   = argBool("nWash");
  if (server.hasArg("quietFrom"))   settings.quietFrom = constrain(argLong("quietFrom", -1), -1, 23);
  if (server.hasArg("quietTo"))     settings.quietTo   = constrain(argLong("quietTo", -1), -1, 23);
  settingsSave();
  sendOk("저장했어요");
}

// 미확인·응답 없음 기록만 사용자가 상태를 바꿀 수 있음
static bool changeableStatus(uint8_t st) {
  return st == EV_UNCONFIRMED || st == EV_NORESP;
}

static void handleCommand() {
  String cmd = server.arg("cmd");
  uint32_t id = (uint32_t)argLong("id", 0);

  if (cmd == "confirm") {
    if (cmdConfirm()) sendOk("꺼냈어요로 처리했어요");
    else sendErr("지금은 경고 중이 아니에요");

  } else if (cmd == "falsealarm" || cmd == "resolve") {
    uint8_t newStatus = (cmd == "falsealarm") ? EV_FALSE : EV_RESOLVED;
    if (cmd == "falsealarm" && (id == 0 || id == currentWarnId())) {
      if (cmdFalseAlarm()) sendOk("금속이 아니었던 것으로 기록했어요");
      else sendErr("지금은 경고 중이 아니에요");
      return;
    }
    const Event* e = historyFind(id);
    if (!e) { sendErr("기록을 찾지 못했어요"); return; }
    if (!changeableStatus(e->status)) { sendErr("이 기록은 바꿀 수 없어요"); return; }
    historySetStatus(id, newStatus);
    cmdAfterHistoryChange();
    sendOk(newStatus == EV_RESOLVED ? "해결했어요" : "금속이 아니었던 것으로 기록했어요");

  } else if (cmd == "resolveall") {
    int n = cmdResolveAll();
    String msg = String("미확인 ") + n + "건을 해결했어요";
    sendOk(msg.c_str());

  } else if (cmd == "item") {
    if (historySetItem(id, (uint8_t)argLong("item", 0))) sendOk();
    else sendErr("기록을 찾지 못했어요");

  } else if (cmd == "mute") {
    settings.muted = !settings.muted;
    settingsSave();
    buzz(false);
    sendOk(settings.muted ? "무음 모드를 켰어요" : "무음 모드를 껐어요");

  } else if (cmd == "test") {
    sendOk("점검 중이에요");          // 먼저 답하고 LED·부저 시험
    testPattern();
    checkpointRedraw();

  } else if (cmd == "tare") {
    if (!scaleReady()) { sendErr("로드셀이 연결되지 않았어요"); return; }
    scaleTare();
    sendOk("무게 0점을 맞췄어요");

  } else if (cmd == "calibrate") {
    float grams = server.arg("grams").toFloat();
    if (scaleCalibrate(grams)) sendOk("보정을 마쳤어요");
    else sendErr("0점을 맞춘 뒤 물건을 올리고, 50g 이상의 무게를 입력해 주세요");

  } else if (cmd == "reset") {
    historyClear();
    cmdResetState();
    sendOk("기록과 횟수를 모두 지웠어요");

  } else {
    sendErr("모르는 명령이에요");
  }
}

static void handleWash() {
  String action = server.arg("action");
  uint16_t course = (uint16_t)constrain(argLong("course", settings.courseMin), 10, 240);
  if (action == "start") {
    washStart(course);
    sendOk("세탁을 시작했어요");
  } else if (action == "stop") {
    washStop();
    sendOk("세탁을 멈췄어요");
  } else if (action == "course") {
    washSetCourse(course);
    sendOk("코스를 바꿨어요");
  } else {
    sendErr("모르는 동작이에요");
  }
}

// ---------- Wi-Fi ----------
static void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("taltal");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.printf("[Wi-Fi] '%s' 연결 중", WIFI_SSID);
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 10000) {
    delay(500);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    staMode = true;
    WiFi.setAutoReconnect(true);
    configTime(GMT_OFFSET_SEC, 0, "pool.ntp.org", "time.google.com");   // 실제 시각 받기
    Serial.println("\n[Wi-Fi] 연결됨!");
  } else {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    staMode = false;
    Serial.printf("\n[Wi-Fi] 핫스팟 연결 실패 → ESP32가 Wi-Fi '%s'(비밀번호 %s)를 만들었어요\n", AP_SSID, AP_PASS);
  }
}

// ---------- 공개 함수 ----------
void webBegin() {
  connectWiFi();
  if (MDNS.begin("taltal")) MDNS.addService("http", "tcp", 80);

  fsOk = LittleFS.begin(true);
  if (!fsOk) Serial.println("[웹] LittleFS를 열지 못함");
  else if (!LittleFS.exists("/index.html")) Serial.println("[웹] 앱 파일이 없어요 → Upload LittleFS 실행 필요");

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/history", HTTP_GET, handleHistory);
  server.on("/api/settings", HTTP_GET, handleGetSettings);
  server.on("/api/settings", HTTP_POST, handleSetSettings);
  server.on("/api/command", HTTP_POST, handleCommand);
  server.on("/api/wash", HTTP_POST, handleWash);
  server.onNotFound(handleFile);
  server.begin();

  Serial.print("[웹] 휴대폰 브라우저에서 열 주소: ");
  Serial.println(webAddress());
}

void webUpdate() {
  server.handleClient();
}

bool webOnline() {
  return staMode && WiFi.status() == WL_CONNECTED;
}

String webAddress() {
  IPAddress ip = staMode ? WiFi.localIP() : WiFi.softAPIP();
  return String("http://") + ip.toString();
}
