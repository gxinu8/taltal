// =====================================================================
//  history — 금속 감지 기록, 세탁 기록, 누적 횟수
//  ESP32 내부 저장 공간(NVS)에 저장해서 전원을 꺼도 남습니다.
//  (앱 파일을 다시 올려도 지워지지 않음)
// =====================================================================
#pragma once
#include <Arduino.h>

// 감지 기록의 상태
enum EvStatus : uint8_t {
  EV_OPEN        = 0,  // 경고 중 (아직 처리 안 됨)
  EV_CONFIRMED   = 1,  // 꺼냈어요 (버튼 또는 앱)
  EV_FALSE       = 2,  // 괜찮아요 (지퍼·단추 등 금속이 아니었음)
  EV_UNCONFIRMED = 3,  // 확인 없이 바구니에 넣음 (미확인)
  EV_RESOLVED    = 4,  // 미확인이었다가 나중에 해결함
  EV_NORESP      = 5   // 경고 뒤 30초 동안 아무 반응 없음
};

// 어느 주머니
constexpr uint8_t SIDE_L = 1;
constexpr uint8_t SIDE_R = 2;

// 나온 물건 (앱에서 사용자가 고름)
enum Item : uint8_t { IT_NONE = 0, IT_COIN, IT_KEY, IT_EARPHONE, IT_LIGHTER, IT_CLIP, IT_ETC, IT_COUNT };

struct Event {        // 16바이트
  uint32_t id;
  uint32_t epoch;     // 실제 시각 (인터넷 시간을 모르면 0)
  uint32_t up;        // 켜진 뒤 지난 초
  uint8_t  side;      // SIDE_L | SIDE_R
  uint8_t  status;    // EvStatus
  uint8_t  item;      // Item
  uint8_t  boot;      // 몇 번째로 켜졌을 때의 기록인지 (하위 8비트)
};

struct Wash {         // 20바이트
  uint32_t id;
  uint32_t epoch;
  uint32_t up;
  uint16_t courseMin;
  uint16_t weightG;   // 세탁 시작 때 빨래 양
  uint8_t  unconfirmed;  // 그때 남아 있던 미확인 수
  uint8_t  done;      // 0 진행 중, 1 끝남, 2 중지
  uint8_t  boot;
  uint8_t  reserved;
};

struct Counts {
  uint32_t pass;
  uint32_t warn;
  uint32_t unconfirmed;
};

void         historyBegin();
uint32_t     historyBootNo();

uint32_t     historyAddEvent(uint8_t side);                 // 새 경고 → 기록 id
bool         historySetStatus(uint32_t id, uint8_t status);
bool         historySetItem(uint32_t id, uint8_t item);
const Event* historyFind(uint32_t id);
int          historyOpenUnconfirmed();                      // 아직 해결 안 된 미확인 수
int          historyResolveAllUnconfirmed();                // 버튼으로 한꺼번에 해결

uint32_t     historyAddWash(uint16_t courseMin, uint16_t weightG, uint8_t unconfirmed);
bool         historyEndWash(uint32_t id, uint8_t doneCode);
bool         historySetWashCourse(uint32_t id, uint16_t courseMin);

const Counts& historyCounts();
void         historyCountPass();
void         historyClear();

String       historyJson();    // /api/history 응답
