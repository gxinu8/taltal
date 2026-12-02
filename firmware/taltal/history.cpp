#include "history.h"
#include "config.h"
#include "settings.h"
#include <Preferences.h>
#include <time.h>

static Event    events[MAX_EVENTS];   // [0]이 가장 최근
static int      evCount = 0;
static Wash     washes[MAX_WASHES];   // [0]이 가장 최근
static int      waCount = 0;
static Counts   counts = {0, 0, 0};
static uint32_t nextId = 1;
static uint32_t bootNo = 0;
static Preferences prefs;

static uint32_t nowEpoch() {
  return timeKnown() ? (uint32_t)time(nullptr) : 0;
}

static void save() {
  prefs.begin("taltal-h", false);
  if (evCount > 0) prefs.putBytes("ev", events, sizeof(Event) * evCount);
  else prefs.remove("ev");
  prefs.putInt("evn", evCount);
  if (waCount > 0) prefs.putBytes("wa", washes, sizeof(Wash) * waCount);
  else prefs.remove("wa");
  prefs.putInt("wan", waCount);
  prefs.putBytes("cnt", &counts, sizeof(counts));
  prefs.putUInt("nid", nextId);
  prefs.end();
}

void historyBegin() {
  prefs.begin("taltal-h", false);
  evCount = prefs.getInt("evn", 0);
  if (evCount < 0 || evCount > MAX_EVENTS) evCount = 0;
  if (evCount > 0 && prefs.getBytes("ev", events, sizeof(Event) * evCount) != sizeof(Event) * evCount) evCount = 0;
  waCount = prefs.getInt("wan", 0);
  if (waCount < 0 || waCount > MAX_WASHES) waCount = 0;
  if (waCount > 0 && prefs.getBytes("wa", washes, sizeof(Wash) * waCount) != sizeof(Wash) * waCount) waCount = 0;
  if (prefs.getBytes("cnt", &counts, sizeof(counts)) != sizeof(counts)) counts = {0, 0, 0};
  nextId = prefs.getUInt("nid", 1);
  bootNo = prefs.getUInt("boot", 0) + 1;
  prefs.putUInt("boot", bootNo);
  prefs.end();

  // 전원이 꺼지기 전에 '경고 중'이던 기록은 '응답 없음'으로, 진행 중이던 세탁은 '중지'로 정리
  bool changed = false;
  for (int i = 0; i < evCount; i++) {
    if (events[i].status == EV_OPEN) { events[i].status = EV_NORESP; changed = true; }
  }
  for (int i = 0; i < waCount; i++) {
    if (washes[i].done == 0) { washes[i].done = 2; changed = true; }
  }
  if (changed) save();
  Serial.printf("[기록] 감지 기록 %d개, 세탁 기록 %d개 불러옴 (%u번째 켜짐)\n", evCount, waCount, (unsigned)bootNo);
}

uint32_t historyBootNo() { return bootNo; }

uint32_t historyAddEvent(uint8_t side) {
  if (evCount == MAX_EVENTS) evCount--;                         // 가장 오래된 기록 버림
  memmove(&events[1], &events[0], sizeof(Event) * evCount);
  Event& e = events[0];
  e.id = nextId++;
  e.epoch = nowEpoch();
  e.up = millis() / 1000;
  e.side = side;
  e.status = EV_OPEN;
  e.item = IT_NONE;
  e.boot = (uint8_t)(bootNo & 0xFF);
  evCount++;
  counts.warn++;
  save();
  return e.id;
}

static Event* findMutable(uint32_t id) {
  for (int i = 0; i < evCount; i++) if (events[i].id == id) return &events[i];
  return nullptr;
}

const Event* historyFind(uint32_t id) { return findMutable(id); }

bool historySetStatus(uint32_t id, uint8_t status) {
  Event* e = findMutable(id);
  if (!e || status > EV_NORESP) return false;
  if (e->status == status) return true;
  if (status == EV_UNCONFIRMED) counts.unconfirmed++;
  e->status = status;
  save();
  return true;
}

bool historySetItem(uint32_t id, uint8_t item) {
  Event* e = findMutable(id);
  if (!e || item >= IT_COUNT) return false;
  e->item = item;
  save();
  return true;
}

int historyOpenUnconfirmed() {
  int n = 0;
  for (int i = 0; i < evCount; i++) if (events[i].status == EV_UNCONFIRMED) n++;
  return n;
}

int historyResolveAllUnconfirmed() {
  int n = 0;
  for (int i = 0; i < evCount; i++) {
    if (events[i].status == EV_UNCONFIRMED) { events[i].status = EV_RESOLVED; n++; }
  }
  if (n) save();
  return n;
}

uint32_t historyAddWash(uint16_t courseMin, uint16_t weightG, uint8_t unconfirmed) {
  if (waCount == MAX_WASHES) waCount--;
  memmove(&washes[1], &washes[0], sizeof(Wash) * waCount);
  Wash& w = washes[0];
  w.id = nextId++;
  w.epoch = nowEpoch();
  w.up = millis() / 1000;
  w.courseMin = courseMin;
  w.weightG = weightG;
  w.unconfirmed = unconfirmed;
  w.done = 0;
  w.boot = (uint8_t)(bootNo & 0xFF);
  w.reserved = 0;
  waCount++;
  save();
  return w.id;
}

static Wash* findWash(uint32_t id) {
  for (int i = 0; i < waCount; i++) if (washes[i].id == id) return &washes[i];
  return nullptr;
}

bool historyEndWash(uint32_t id, uint8_t doneCode) {
  Wash* w = findWash(id);
  if (!w) return false;
  w->done = doneCode;
  save();
  return true;
}

bool historySetWashCourse(uint32_t id, uint16_t courseMin) {
  Wash* w = findWash(id);
  if (!w) return false;
  w->courseMin = courseMin;
  save();
  return true;
}

const Counts& historyCounts() { return counts; }

void historyCountPass() {
  counts.pass++;
  save();
}

void historyClear() {
  evCount = 0;
  waCount = 0;
  counts = {0, 0, 0};
  save();
}

String historyJson() {
  String j;
  j.reserve(160 + evCount * 80 + waCount * 90);
  j += "{\"now\":";      j += nowEpoch();
  j += ",\"up\":";       j += (uint32_t)(millis() / 1000);
  j += ",\"boot\":";     j += (uint32_t)(bootNo & 0xFF);
  j += ",\"counts\":{\"pass\":"; j += counts.pass;
  j += ",\"warn\":";     j += counts.warn;
  j += ",\"unconfirmed\":"; j += counts.unconfirmed;
  j += "},\"events\":[";
  for (int i = 0; i < evCount; i++) {
    const Event& e = events[i];
    if (i) j += ',';
    j += "{\"id\":";     j += e.id;
    j += ",\"t\":";      j += e.epoch;
    j += ",\"up\":";     j += e.up;
    j += ",\"b\":";      j += (uint32_t)e.boot;
    j += ",\"side\":";   j += (uint32_t)e.side;
    j += ",\"status\":"; j += (uint32_t)e.status;
    j += ",\"item\":";   j += (uint32_t)e.item;
    j += '}';
  }
  j += "],\"washes\":[";
  for (int i = 0; i < waCount; i++) {
    const Wash& w = washes[i];
    if (i) j += ',';
    j += "{\"id\":";     j += w.id;
    j += ",\"t\":";      j += w.epoch;
    j += ",\"up\":";     j += w.up;
    j += ",\"b\":";      j += (uint32_t)w.boot;
    j += ",\"course\":"; j += (uint32_t)w.courseMin;
    j += ",\"g\":";      j += (uint32_t)w.weightG;
    j += ",\"unc\":";    j += (uint32_t)w.unconfirmed;
    j += ",\"done\":";   j += (uint32_t)w.done;
    j += '}';
  }
  j += "]}";
  return j;
}
