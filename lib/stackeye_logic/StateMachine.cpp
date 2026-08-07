#include "StateMachine.h"

// 遷移表(仕様§3)。網羅されない組合せは状態維持+ACT_NONE。
Actions StateMachine::handleEvent(Event e) {
  switch (state_) {
    case State::S0_IDLE:
      if (e == Event::TOUCH) {
        state_ = State::S1_SELECT;
        return ACT_NONE;
      }
      if (e == Event::TICK_3MIN_IDLE) {
        return ACT_DIM_SCREEN;
      }
      return ACT_NONE;

    case State::S1_SELECT:
      if (e == Event::ITEM_SELECTED) {
        state_ = State::S2_SEARCH;
        return ACT_PLAY_SELECT_SOUND | ACT_RESET_FILTER;
      }
      return ACT_NONE;

    case State::S2_SEARCH:
      if (e == Event::DETECTION_CONFIRMED) {
        state_ = State::S3_FOUND;
        return ACT_START_FOUND_EFFECT;
      }
      return ACT_NONE;

    case State::S3_FOUND:
      if (e == Event::FOUND_ANIM_DONE) {
        state_ = State::S4_HOLD;
        return ACT_NONE;
      }
      return ACT_NONE;

    case State::S4_HOLD:
      if (e == Event::TOUCH) {
        state_ = State::S2_SEARCH;
        return ACT_RESET_FILTER;
      }
      if (e == Event::LONG_PRESS) {
        state_ = State::S1_SELECT;
        return ACT_NONE;
      }
      return ACT_NONE;
  }
  return ACT_NONE;
}
