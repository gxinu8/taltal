// =====================================================================
//  sensors — 센서 읽기 (금속 2개, IR, 로드셀, 버튼)
// =====================================================================
#pragma once
#include <Arduino.h>

void  sensorsBegin();
void  sensorsUpdate();            // loop()마다 호출: 무게 갱신, 버튼 읽기

bool  metalLeft();                // 왼쪽 금속 센서에 지금 금속이 닿아 있나
bool  metalRight();               // 오른쪽
bool  clothOnPad();               // IR 센서: 패드 위에 옷이 있나
bool  buttonPressed();            // 버튼이 눌렸나 (한 번 누르면 한 번만 true)

bool  scaleReady();               // HX711(로드셀)이 연결되어 있나
float weightG();                  // 바구니 무게 (g, 흔들림을 줄인 값)
void  scaleTare();                // 지금 무게를 0점으로
bool  scaleCalibrate(float knownG);  // 무게를 아는 물건을 올리고 보정
