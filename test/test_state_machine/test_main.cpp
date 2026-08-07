#include <unity.h>
#include "StateMachine.h"

void setUp() {}
void tearDown() {}

// ---- 1. 初期状態 ----

void test_initial_state_is_S0_IDLE() {
  StateMachine sm;
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S0_IDLE), static_cast<uint8_t>(sm.state()));
}

// ---- 2. 遷移表の7行 ----

void test_S0_IDLE_TOUCH_to_S1_SELECT() {
  StateMachine sm;
  Actions a = sm.handleEvent(Event::TOUCH);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S1_SELECT), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

void test_S0_IDLE_TICK_3MIN_IDLE_stays_S0_with_DIM_SCREEN() {
  StateMachine sm;
  Actions a = sm.handleEvent(Event::TICK_3MIN_IDLE);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S0_IDLE), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_DIM_SCREEN, a);
}

void test_S1_SELECT_ITEM_SELECTED_to_S2_SEARCH() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH); // S0 -> S1
  Actions a = sm.handleEvent(Event::ITEM_SELECTED);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S2_SEARCH), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(static_cast<Actions>(ACT_PLAY_SELECT_SOUND | ACT_RESET_FILTER), a);
}

void test_S2_SEARCH_DETECTION_CONFIRMED_to_S3_FOUND() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH);          // S0 -> S1
  sm.handleEvent(Event::ITEM_SELECTED);  // S1 -> S2
  Actions a = sm.handleEvent(Event::DETECTION_CONFIRMED);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S3_FOUND), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_START_FOUND_EFFECT, a);
}

void test_S3_FOUND_FOUND_ANIM_DONE_to_S4_HOLD() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH);
  sm.handleEvent(Event::ITEM_SELECTED);
  sm.handleEvent(Event::DETECTION_CONFIRMED);
  Actions a = sm.handleEvent(Event::FOUND_ANIM_DONE);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S4_HOLD), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

void test_S4_HOLD_TOUCH_to_S2_SEARCH() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH);
  sm.handleEvent(Event::ITEM_SELECTED);
  sm.handleEvent(Event::DETECTION_CONFIRMED);
  sm.handleEvent(Event::FOUND_ANIM_DONE);
  Actions a = sm.handleEvent(Event::TOUCH);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S2_SEARCH), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_RESET_FILTER, a);
}

void test_S4_HOLD_LONG_PRESS_to_S1_SELECT() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH);
  sm.handleEvent(Event::ITEM_SELECTED);
  sm.handleEvent(Event::DETECTION_CONFIRMED);
  sm.handleEvent(Event::FOUND_ANIM_DONE);
  Actions a = sm.handleEvent(Event::LONG_PRESS);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S1_SELECT), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

// ---- 3. S1_SELECT の複合アクション(ビット個別検証) ----

void test_S1_SELECT_ITEM_SELECTED_action_bits_are_exactly_two() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH); // S0 -> S1
  Actions a = sm.handleEvent(Event::ITEM_SELECTED);
  TEST_ASSERT_TRUE((a & ACT_PLAY_SELECT_SOUND) != 0);
  TEST_ASSERT_TRUE((a & ACT_RESET_FILTER) != 0);
  TEST_ASSERT_TRUE((a & ACT_START_FOUND_EFFECT) == 0);
  TEST_ASSERT_TRUE((a & ACT_DIM_SCREEN) == 0);
}

// ---- 4. 無効イベントで状態維持+ACT_NONE ----

void test_S0_IDLE_DETECTION_CONFIRMED_is_ignored() {
  StateMachine sm;
  Actions a = sm.handleEvent(Event::DETECTION_CONFIRMED);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S0_IDLE), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

void test_S2_SEARCH_TOUCH_is_ignored() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH);
  sm.handleEvent(Event::ITEM_SELECTED); // now S2
  Actions a = sm.handleEvent(Event::TOUCH);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S2_SEARCH), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

void test_S3_FOUND_TOUCH_is_ignored() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH);
  sm.handleEvent(Event::ITEM_SELECTED);
  sm.handleEvent(Event::DETECTION_CONFIRMED); // now S3
  Actions a = sm.handleEvent(Event::TOUCH);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S3_FOUND), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

void test_S3_FOUND_DETECTION_CONFIRMED_is_ignored() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH);
  sm.handleEvent(Event::ITEM_SELECTED);
  sm.handleEvent(Event::DETECTION_CONFIRMED); // now S3
  Actions a = sm.handleEvent(Event::DETECTION_CONFIRMED);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S3_FOUND), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

void test_S1_SELECT_TOUCH_is_ignored() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH); // now S1
  Actions a = sm.handleEvent(Event::TOUCH);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S1_SELECT), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

void test_S4_HOLD_ITEM_SELECTED_is_ignored() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH);
  sm.handleEvent(Event::ITEM_SELECTED);
  sm.handleEvent(Event::DETECTION_CONFIRMED);
  sm.handleEvent(Event::FOUND_ANIM_DONE); // now S4
  Actions a = sm.handleEvent(Event::ITEM_SELECTED);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S4_HOLD), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

// ---- 5. 一巡シナリオ(S0 -> S1 -> S2 -> S3 -> S4 -> S2再探索) ----

void test_full_cycle_scenario_S0_to_S4_then_retouch_to_S2() {
  StateMachine sm;

  sm.handleEvent(Event::TOUCH);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S1_SELECT), static_cast<uint8_t>(sm.state()));

  sm.handleEvent(Event::ITEM_SELECTED);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S2_SEARCH), static_cast<uint8_t>(sm.state()));

  sm.handleEvent(Event::DETECTION_CONFIRMED);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S3_FOUND), static_cast<uint8_t>(sm.state()));

  sm.handleEvent(Event::FOUND_ANIM_DONE);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S4_HOLD), static_cast<uint8_t>(sm.state()));

  Actions a = sm.handleEvent(Event::TOUCH);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S2_SEARCH), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_RESET_FILTER, a);
}

// ---- 6. S4 -> LONG_PRESS -> S1 シナリオ ----

void test_S4_HOLD_scenario_long_press_returns_to_S1_SELECT() {
  StateMachine sm;

  sm.handleEvent(Event::TOUCH);
  sm.handleEvent(Event::ITEM_SELECTED);
  sm.handleEvent(Event::DETECTION_CONFIRMED);
  sm.handleEvent(Event::FOUND_ANIM_DONE);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S4_HOLD), static_cast<uint8_t>(sm.state()));

  Actions a = sm.handleEvent(Event::LONG_PRESS);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S1_SELECT), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

// ---- 7. TICK_3MIN_IDLE が S0 以外では ACT_NONE で状態維持 ----

void test_TICK_3MIN_IDLE_on_S2_SEARCH_is_ignored() {
  StateMachine sm;
  sm.handleEvent(Event::TOUCH);
  sm.handleEvent(Event::ITEM_SELECTED); // now S2
  Actions a = sm.handleEvent(Event::TICK_3MIN_IDLE);
  TEST_ASSERT_EQUAL(static_cast<uint8_t>(State::S2_SEARCH), static_cast<uint8_t>(sm.state()));
  TEST_ASSERT_EQUAL(ACT_NONE, a);
}

int runUnityTests() {
  UNITY_BEGIN();

  RUN_TEST(test_initial_state_is_S0_IDLE);

  RUN_TEST(test_S0_IDLE_TOUCH_to_S1_SELECT);
  RUN_TEST(test_S0_IDLE_TICK_3MIN_IDLE_stays_S0_with_DIM_SCREEN);
  RUN_TEST(test_S1_SELECT_ITEM_SELECTED_to_S2_SEARCH);
  RUN_TEST(test_S2_SEARCH_DETECTION_CONFIRMED_to_S3_FOUND);
  RUN_TEST(test_S3_FOUND_FOUND_ANIM_DONE_to_S4_HOLD);
  RUN_TEST(test_S4_HOLD_TOUCH_to_S2_SEARCH);
  RUN_TEST(test_S4_HOLD_LONG_PRESS_to_S1_SELECT);

  RUN_TEST(test_S1_SELECT_ITEM_SELECTED_action_bits_are_exactly_two);

  RUN_TEST(test_S0_IDLE_DETECTION_CONFIRMED_is_ignored);
  RUN_TEST(test_S2_SEARCH_TOUCH_is_ignored);
  RUN_TEST(test_S3_FOUND_TOUCH_is_ignored);
  RUN_TEST(test_S3_FOUND_DETECTION_CONFIRMED_is_ignored);
  RUN_TEST(test_S1_SELECT_TOUCH_is_ignored);
  RUN_TEST(test_S4_HOLD_ITEM_SELECTED_is_ignored);

  RUN_TEST(test_full_cycle_scenario_S0_to_S4_then_retouch_to_S2);
  RUN_TEST(test_S4_HOLD_scenario_long_press_returns_to_S1_SELECT);

  RUN_TEST(test_TICK_3MIN_IDLE_on_S2_SEARCH_is_ignored);

  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
  delay(2000);  // USB CDC接続待ち
  runUnityTests();
}
void loop() {}
#else
int main() { return runUnityTests(); }
#endif
