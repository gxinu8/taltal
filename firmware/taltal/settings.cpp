#include "settings.h"
#include <Preferences.h>
#include <time.h>

Settings settings;
static Preferences prefs;

void settingsLoad() {
  prefs.begin("taltal-s", true);   // 읽기 전용 (처음이면 기본값 사용)
  settings.calFactor   = prefs.getFloat("cal", 420.0f);
  settings.metalHoldMs = prefs.getUShort("hold", 300);
  settings.weightJumpG = prefs.getUShort("jump", 200);
  settings.fullG       = prefs.getUShort("full", 3000);
  settings.courseMin   = prefs.getUShort("course", 60);
  settings.muted       = prefs.getBool("muted", false);
  settings.nWarn       = prefs.getBool("nWarn", true);
  settings.nUnconf     = prefs.getBool("nUnconf", true);
  settings.nFull       = prefs.getBool("nFull", true);
  settings.nWash       = prefs.getBool("nWash", true);
  settings.quietFrom   = prefs.getChar("qFrom", -1);
  settings.quietTo     = prefs.getChar("qTo", -1);
  prefs.end();
  if (settings.calFactor == 0) settings.calFactor = 420.0f;
}

void settingsSave() {
  prefs.begin("taltal-s", false);
  prefs.putFloat("cal", settings.calFactor);
  prefs.putUShort("hold", settings.metalHoldMs);
  prefs.putUShort("jump", settings.weightJumpG);
  prefs.putUShort("full", settings.fullG);
  prefs.putUShort("course", settings.courseMin);
  prefs.putBool("muted", settings.muted);
  prefs.putBool("nWarn", settings.nWarn);
  prefs.putBool("nUnconf", settings.nUnconf);
  prefs.putBool("nFull", settings.nFull);
  prefs.putBool("nWash", settings.nWash);
  prefs.putChar("qFrom", settings.quietFrom);
  prefs.putChar("qTo", settings.quietTo);
  prefs.end();
}

bool timeKnown() {
  return time(nullptr) > 1700000000;   // 2023년 이후면 NTP로 시각을 받은 것
}

bool isQuietTime() {
  if (settings.quietFrom < 0 || settings.quietTo < 0) return false;
  if (settings.quietFrom == settings.quietTo) return false;
  if (!timeKnown()) return false;
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  int h = t.tm_hour;
  if (settings.quietFrom < settings.quietTo) {
    return h >= settings.quietFrom && h < settings.quietTo;      // 예: 13시~15시
  }
  return h >= settings.quietFrom || h < settings.quietTo;        // 예: 22시~7시 (자정을 넘김)
}
