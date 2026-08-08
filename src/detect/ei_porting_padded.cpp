// Edge Impulse SDKの弱シンボル ei_malloc/ei_calloc/ei_free の上書き実装。
//
// 背景(M2実測): ESP-NNのESP32-S3ベクトルカーネルはテンソル末尾を16バイト
// 単位のストアで書き切るため、tensor arena直後のヒープブロックヘッダ
// (poison header 0xabba1234)を数バイト上書きし、arena解放時に
// 「assert failed: multi_heap_free (head != NULL)」で毎回クラッシュした。
// 確保サイズに末尾余白を足すことでベクトルストアのはみ出しを吸収する。
// (SDK側 ei_classifier_porting.cpp の同名関数は __attribute__((weak)))
#include "edge-impulse-sdk/porting/ei_classifier_porting.h"

#include <esp_heap_caps.h>
#include <string.h>

namespace {
constexpr size_t kTailPadding = 128;  // ベクトル幅16Bに対し十分な余白
}

void *ei_malloc(size_t size) {
  return heap_caps_aligned_alloc(16, size + kTailPadding, MALLOC_CAP_DEFAULT);
}

void *ei_calloc(size_t nitems, size_t size) {
  const size_t total = nitems * size + kTailPadding;
  void *p = heap_caps_aligned_alloc(16, total, MALLOC_CAP_DEFAULT);
  if (p) {
    memset(p, 0, total);
  }
  return p;
}

void ei_free(void *ptr) {
  free(ptr);  // IDF5ではaligned_alloc由来のポインタもfree()で解放可能
}
