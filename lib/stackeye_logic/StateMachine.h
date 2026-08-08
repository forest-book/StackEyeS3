#pragma once
#include <cstdint>

enum class State : uint8_t { S0_IDLE, S1_SELECT, S2_SEARCH, S3_FOUND, S4_HOLD };
enum class Event : uint8_t {
  TOUCH,               // 画面タッチ(短)
  LONG_PRESS,          // 800ms以上の長押し(判定は呼び出し側)
  ITEM_SELECTED,       // S1で品目タッチ
  DETECTION_CONFIRMED, // デバウンス確定(DetectionFilterが判定)
  FOUND_ANIM_DONE,     // S3演出完了(1.2s、計時は呼び出し側)
  TICK_3MIN_IDLE       // S0で3分無操作(計時は呼び出し側)
};

// アクションはビットマスク(1遷移で複数アクションが必要な場合があるため)
using Actions = uint8_t;
constexpr Actions ACT_NONE               = 0;
constexpr Actions ACT_PLAY_SELECT_SOUND  = 1 << 0;
constexpr Actions ACT_START_FOUND_EFFECT = 1 << 1;
constexpr Actions ACT_DIM_SCREEN         = 1 << 2;
constexpr Actions ACT_RESET_FILTER       = 1 << 3;

// S0〜S4状態機械(仕様§3)。ハード操作は呼び出し側がActionsを解釈して実行する。
// Arduino API禁止(nativeテスト可能に保つ)。
class StateMachine {
 public:
  State state() const { return state_; }
  Actions handleEvent(Event e);

 private:
  State state_ = State::S0_IDLE;
};
