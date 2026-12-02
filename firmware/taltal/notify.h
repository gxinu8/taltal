// =====================================================================
//  notify — (선택) 텔레그램으로 휴대폰 잠금 화면 알림 보내기
//  secrets.h에서 TELEGRAM_ENABLED를 1로 바꾸면 켜집니다.
//  보내는 일은 따로 돌아가는 작업(태스크)이 맡아서 검사 동작이 멈추지 않습니다.
// =====================================================================
#pragma once
#include <Arduino.h>

void notifyBegin();
bool notifyEnabled();
void notifySend(const String& text);   // 방해금지 시간이면 보내지 않음
