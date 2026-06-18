#include "sensors.h"
#include "display.h"   // drawStaticLayout()

// ── touchISR ─────────────────────────────────────────────────
// XPT2046 T_IRQ kéo LOW khi chạm → FALLING interrupt
void IRAM_ATTR touchISR() {
    unsigned long now = millis();
    // Chống nhiễu & rung (debounce): chỉ nhận chạm nếu cách lần trước > 200ms
    if (now - g_lastTouchTime > 200) {
        g_lastTouchTime = now;
    }
}

// ── touchMonitorTask ─────────────────────────────────────────
void touchMonitorTask(void* parameter) {
    for (;;) {
        unsigned long currentMillis = millis();
        bool isTouched = false;

        // LUÔN đọc SPI mỗi vòng lặp (100ms) để đảm bảo độ nhạy cao nhất 
        // TĂNG thời gian chờ Mutex lên 100ms để chắc chắn không bị trượt khi màn hình đang vẽ (updateUI)
        if (xSemaphoreTake(tftMutex, pdMS_TO_TICKS(100))) {
            isTouched = ts.touched();
            xSemaphoreGive(tftMutex);
        }

        // Chỉ đọc phần cứng để xác nhận có chạm thực sự hay không
        bool physical_touch = isTouched || (digitalRead(TOUCH_IRQ_PIN) == LOW);

        // Cập nhật g_lastTouchTime nếu phát hiện chạm phần cứng
        if (physical_touch) {
            // Thêm lại debounce giống hệt nguyên bản để tránh nhiễu
            if (currentMillis - g_lastTouchTime > 200) {
                g_lastTouchTime = currentMillis;
            }
        }

        // --- Logic Chạm Toàn Màn Hình (Giữ 1 giây để thu âm) ---
        static unsigned long touch_start_time = 0;

        // Dùng touch_detected (đã có debounce 500ms) để không bị hụt nhịp
        bool touch_detected = physical_touch || (g_lastTouchTime > 0 && (currentMillis - g_lastTouchTime) < 500);

        // Bỏ việc lấy tọa độ TS_Point vì không cần phân biệt nút nhấn nữa
        if (touch_detected) {
            // Nếu mới bắt đầu chạm
            if (touch_start_time == 0) {
                touch_start_time = currentMillis;
            } 
            // Nếu đã giữ đủ 1000ms (1 giây) và chưa vào trạng thái thu âm
            else if (currentMillis - touch_start_time >= 1000) {
                if (!g_isRecording) {
                    g_isRecording = true;
                    g_aiState = AI_LISTENING;
                    updateUI(); // Bắt buộc vẽ ngay lập tức trên Core 0
                    xEventGroupSetBits(systemEvents, EV_RECORD_START);
                    Serial.println("[MIC] Đã giữ 1 giây -> BẮT ĐẦU THU ÂM");
                }
            }
        } else {
            // Nhả tay (hoặc hết thời gian debounce 500ms sau khi nhả tay)
            if (g_isRecording) {
                g_isRecording = false;
                g_aiState = AI_THINKING;
                updateUI(); // Bắt buộc vẽ ngay lập tức trên Core 0
                xEventGroupSetBits(systemEvents, EV_RECORD_STOP);
                Serial.println("[MIC] Đã thả tay -> KẾT THÚC THU ÂM");
            }
            touch_start_time = 0;
        }
        // --------------------------------------------------------

        unsigned long elapsed = currentMillis - g_lastTouchTime;

        // Giữ màn hình sáng nếu AI đang bận (nghe, suy nghĩ, hoặc nói)
        if (g_aiState != AI_IDLE) {
            // CHỈ gán elapsed = 0 để lừa logic tắt màn hình, KHÔNG ghi đè g_lastTouchTime
            // vì g_lastTouchTime còn được dùng để chống nhiễu phím bấm (debounce).
            elapsed = 0;
        }

        // 1. Logic màn hình
        if (elapsed < SCREEN_TIMEOUT_MS) {
            // CÓ CHẠM GẦN ĐÂY
            if (!g_screenOn) {
                g_screenOn = true;
                ledcWrite(TFT_BL_PIN, TFT_BL_DUTY); // Trở về dùng ledcWrite như nguyên bản
                drawStaticLayout();
                Serial.println("[SCREEN] Bật sáng (tap-to-wake)");
            }
        } else {
            // HẾT CHẠM > 30s → tắt đèn nền màn hình
            if (g_screenOn) {
                g_screenOn = false;
                ledcWrite(TFT_BL_PIN, 0);
                Serial.println("[SCREEN] Tắt đèn nền (hết chạm)");
            }
        }

        // 2. Kích hoạt fetch weather mỗi 15 phút (thực thi bởi audioTask Core 1)
        if (currentMillis - g_lastWeatherFetch >= 15 * 60 * 1000UL || g_lastWeatherFetch == 0) {
            g_lastWeatherFetch = currentMillis;
            xEventGroupSetBits(systemEvents, EV_WEATHER_REQUEST);
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
