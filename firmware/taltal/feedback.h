// =====================================================================
//  feedback — 바구니에서 바로 알려 주는 LED 스틱과 부저
//  색은 탈탈 앱의 상태 색과 같은 규칙을 씁니다.
// =====================================================================
#pragma once
#include <Arduino.h>

// 0xRRGGBB (밝기는 config.h의 LED_BRIGHTNESS로 줄어듦)
constexpr uint32_t C_OFF   = 0x000000;
constexpr uint32_t C_IDLE  = 0x141414;  // 대기: 흐린 흰색
constexpr uint32_t C_SCAN  = 0x003CFF;  // 검사 중: 파랑
constexpr uint32_t C_PASS  = 0x00C828;  // 통과: 초록
constexpr uint32_t C_WARN  = 0xFF7800;  // 경고: 주황 (금속 있는 쪽)
constexpr uint32_t C_ALERT = 0xFF0000;  // 미확인: 빨강

void feedbackBegin();
void ledFill(uint32_t left, uint32_t right);  // 왼쪽 4칸, 오른쪽 4칸
void ledScanFrame(int pos);                    // 검사 중 흐르는 불빛 한 칸
void buzz(bool on);                            // 무음·방해금지면 울리지 않음
void beep(unsigned int ms);                    // 짧게 '삑'
void testPattern();                            // 원격 '점검 요청' (무음이어도 울림)
