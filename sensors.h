#pragma once
#include "globals.h"

// ISR: kích hoạt trên FALLING của TOUCH_IRQ_PIN
// (XPT2046 T_IRQ kéo LOW khi chạm màn hình)
void IRAM_ATTR touchISR();

// FreeRTOS task chạy trên Core 0:
//   - Giám sát touch (tap-to-wake / auto-sleep)
//   - Điều khiển màn hình bật/tắt
//   - Kích hoạt TTS khi chạm (cooldown 10 phút)
//   - Kích hoạt fetch weather mỗi 15 phút
void touchMonitorTask(void* parameter);
