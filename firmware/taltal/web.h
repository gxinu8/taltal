// =====================================================================
//  web — Wi-Fi 연결, 탈탈 앱(data/ 폴더) 보내기, 앱용 API
//
//  GET  /api/status    지금 상태, 센서, 무게, 미확인 수, 세탁 진행
//  GET  /api/history   감지 기록, 세탁 기록, 누적 횟수
//  GET  /api/settings  설정값
//  POST /api/settings  설정 바꾸기
//  POST /api/command   cmd=confirm|falsealarm|resolve|resolveall|item|mute|test|tare|calibrate|reset
//  POST /api/wash      action=start|stop|course, course=분
// =====================================================================
#pragma once
#include <Arduino.h>

void   webBegin();     // Wi-Fi 연결 + 서버 시작
void   webUpdate();    // loop()마다 호출
bool   webOnline();    // 인터넷이 되는 핫스팟에 연결되어 있나
String webAddress();   // 휴대폰에서 열 주소
