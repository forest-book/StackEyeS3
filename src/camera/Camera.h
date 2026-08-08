#pragma once
#include <esp_camera.h>

// カメラ初期化。前提: M5.begin() 呼び出し済み(AXP2101がカメラ電源ALDO3を自動ON)
// 失敗時 false。CoreS3内蔵GC0308 / QVGA RGB565 / 内部DRAM fb 1枚 / GRAB_WHEN_EMPTY(理由はCamera.cpp参照)
bool CameraInit();
