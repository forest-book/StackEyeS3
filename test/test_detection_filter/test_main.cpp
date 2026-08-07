#include <unity.h>
#include "DetectionFilter.h"
#include "DetectionTypes.h"

void setUp() {}
void tearDown() {}

static Detection mk(bool found, uint8_t label, float conf, float cx, float cy, uint32_t t) {
  Detection d;
  d.found = found;
  d.labelId = label;
  d.confidence = conf;
  d.cx = cx;
  d.cy = cy;
  d.timestampMs = t;
  return d;
}

// ---- 1. 3連続0.80以上 -> 確定は3回目のみ ----

void test_three_consecutive_at_or_above_threshold_confirms_only_on_third() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 0), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 100), 0, out));
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 200), 0, out));
}

// ---- 2. 確定後は内部状態リセット(4フレーム目はfalse) ----

void test_fourth_consecutive_frame_after_confirm_returns_false() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 0), 0, out);
  f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 100), 0, out);
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 200), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 300), 0, out));
}

// ---- 3. 低信頼度フレームでstreakリセット、その後3連続で確定 ----

void test_low_confidence_frame_breaks_streak_then_confirms_after_three_more() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 0), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 100), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.79f, 0.5f, 0.5f, 200), 0, out));  // 信頼度不足
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 300), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 400), 0, out));
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 500), 0, out));
}

// ---- 4. しきい値ちょうど0.80は有効 ----

void test_confidence_exactly_threshold_is_valid() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.80f, 0.5f, 0.5f, 0), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.80f, 0.5f, 0.5f, 100), 0, out));
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.80f, 0.5f, 0.5f, 200), 0, out));
}

// ---- 5. フレームギャップ(gapResetMsを超える)でstreakが1にリセットされる ----

void test_frame_gap_exceeding_reset_ms_resets_streak_to_one() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 0), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 100), 0, out));
  // t=600: gap = 600-100 = 500 > 400 -> streakは1扱い(このフレーム自身が新streakの1フレーム目)
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 600), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 700), 0, out));
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 800), 0, out));
}

// ---- 6. ギャップがgapResetMsちょうどはリセットしない ----

void test_frame_gap_exactly_equal_reset_ms_does_not_reset() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 0), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 400), 0, out));  // gap=400 (<=400, リセットしない)
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 800), 0, out));  // gap=400 (<=400)
}

// ---- 7. 座標平均 ----

void test_confirmed_coordinates_are_average_of_three_frames() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  f.update(mk(true, 0, 0.90f, 0.2f, 0.1f, 0), 0, out);
  f.update(mk(true, 0, 0.90f, 0.4f, 0.3f, 100), 0, out);
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.6f, 0.5f, 200), 0, out));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.4f, out.cx);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.3f, out.cy);
}

// ---- 8. confidence平均 ----

void test_confirmed_confidence_is_average_of_three_frames() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  f.update(mk(true, 0, 0.8f, 0.5f, 0.5f, 0), 0, out);
  f.update(mk(true, 0, 0.9f, 0.5f, 0.5f, 100), 0, out);
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 1.0f, 0.5f, 0.5f, 200), 0, out));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.9f, out.confidence);
}

// ---- 9. ラベル不一致でstreakリセット ----

void test_label_mismatch_resets_streak() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 0), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 100), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 1, 0.90f, 0.5f, 0.5f, 200), 0, out));  // target=0だがlabel=1
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 300), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 400), 0, out));
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 500), 0, out));
}

// ---- 10. found=falseのフレームでstreakリセット ----

void test_not_found_frame_resets_streak() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 0), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 100), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(false, 0, 0.0f, 0.5f, 0.5f, 200), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 300), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 400), 0, out));
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 500), 0, out));
}

// ---- 11. 途中でreset()呼び出し -> streakクリア ----

void test_reset_clears_streak_mid_sequence() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 0), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 100), 0, out));
  f.reset();
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 200), 0, out));
  TEST_ASSERT_FALSE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 300), 0, out));
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 400), 0, out));
}

// ---- 12. confirmedOut.timestampMs / labelId ----

void test_confirmed_timestamp_and_label_match_spec() {
  DetectionFilter f(0.80f, 3, 400);
  Detection out;
  f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 10), 0, out);
  f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 120), 0, out);
  TEST_ASSERT_TRUE(f.update(mk(true, 0, 0.90f, 0.5f, 0.5f, 230), 0, out));
  TEST_ASSERT_EQUAL_UINT32(230, out.timestampMs);
  TEST_ASSERT_EQUAL_UINT8(0, out.labelId);
  TEST_ASSERT_TRUE(out.found);
}

int runUnityTests() {
  UNITY_BEGIN();

  RUN_TEST(test_three_consecutive_at_or_above_threshold_confirms_only_on_third);
  RUN_TEST(test_fourth_consecutive_frame_after_confirm_returns_false);
  RUN_TEST(test_low_confidence_frame_breaks_streak_then_confirms_after_three_more);
  RUN_TEST(test_confidence_exactly_threshold_is_valid);
  RUN_TEST(test_frame_gap_exceeding_reset_ms_resets_streak_to_one);
  RUN_TEST(test_frame_gap_exactly_equal_reset_ms_does_not_reset);
  RUN_TEST(test_confirmed_coordinates_are_average_of_three_frames);
  RUN_TEST(test_confirmed_confidence_is_average_of_three_frames);
  RUN_TEST(test_label_mismatch_resets_streak);
  RUN_TEST(test_not_found_frame_resets_streak);
  RUN_TEST(test_reset_clears_streak_mid_sequence);
  RUN_TEST(test_confirmed_timestamp_and_label_match_spec);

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
