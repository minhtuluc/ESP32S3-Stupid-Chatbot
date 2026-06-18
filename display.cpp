#include "display.h"
#include "weather.h"   // getWeatherDesc()

// ── Hàm phụ vẽ AI Orb ───────────────────────────────────────
void drawAIOrb(uint16_t color) {
    tft.fillCircle(120, 115, 60, color);
    tft.drawCircle(120, 115, 65, color);
    tft.drawCircle(120, 115, 70, color);
}

// ── Biến cục bộ UI ───────────────────────────────────────────
static String last_ai_response = "";

// ── drawStaticLayout ────────────────────────────────────────
// Bố cục AI Chatbot (Portrait 240×320):
//  Y=0..30    : Header (Giờ, Ngày, Nhiệt độ)
//  Y=40..150  : AI Face / Orb (vòng tròn tâm màn hình)
//  Y=155..175 : Status Text ("Listening...", "Thinking...")
//  Y=180..300 : AI Response Text (Khung chat)
//  Y=310      : Footer (IP Address / System Status)
void drawStaticLayout() {
    if (xSemaphoreTake(tftMutex, pdMS_TO_TICKS(100))) {
        tft.fillScreen(ILI9341_BLACK);
        tft.setTextWrap(true); // Cho phép chữ tự xuống dòng

        // Header line
        tft.drawFastHLine(0, 32, 240, 0x39E7);

        // Draw initial AI Orb (Màu Cyan mặc định - Idle)
        drawAIOrb(0x07FF); // ILI9341_CYAN

        // Footer System Status
        tft.setTextSize(1);
        tft.setTextColor(ILI9341_DARKGREY);
        tft.setCursor(5, 310);
        if (WiFi.status() == WL_CONNECTED) {
            tft.print("IP: ");
            tft.print(WiFi.localIP().toString());
        } else {
            tft.print("WIFI DISCONNECTED");
        }

        xSemaphoreGive(tftMutex);
    }
    
    // Reset dirty-flag UI để updateUI() vẽ lại toàn bộ
    last_minute  = -1;
    last_on_temp = -999.0f;
    last_ai_response = ""; // Reset để vẽ lại Chatbot Text khi Tap-to-wake
}

// ── updateUI ────────────────────────────────────────────────
void updateUI() {
    if (!g_screenOn) return;

    if (!xSemaphoreTake(tftMutex, pdMS_TO_TICKS(50))) return;

    // 1. Cập nhật Đồng hồ (Góc trên trái)
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 10) && timeinfo.tm_min != last_minute) {
        last_minute = timeinfo.tm_min;
        tft.fillRect(0, 0, 150, 30, ILI9341_BLACK);
        
        char timeStr[20];
        snprintf(timeStr, sizeof(timeStr), "%02d:%02d %02d/%02d",
                 timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_mday, timeinfo.tm_mon + 1);
        tft.setTextSize(2);
        tft.setTextColor(ILI9341_WHITE);
        tft.setCursor(5, 10);
        tft.print(timeStr);
    }

    // 2. Cập nhật Nhiệt độ (Góc trên phải)
    if (g_onlineTemp != last_on_temp && g_onlineTemp > 0) {
        last_on_temp = g_onlineTemp;
        tft.fillRect(160, 0, 80, 30, ILI9341_BLACK);
        
        tft.setTextSize(2);
        tft.setTextColor(ILI9341_YELLOW);
        tft.setCursor(165, 10);
        tft.print(String(g_onlineTemp, 1));
        tft.print("C");
    }

        static AIState last_state = AI_IDLE;
        
        // Cập nhật giao diện Orb và Text nếu trạng thái AI thay đổi
        if (g_aiState != last_state) {
            last_state = g_aiState;
            
            if (g_aiState == AI_IDLE) {
                // Trở về nhàn rỗi (Cyan Orb)
                tft.fillRect(0, 190, 240, 25, ILI9341_BLACK); // Xóa text
                drawAIOrb(0x07FF); // Cyan
            } 
            else if (g_aiState == AI_LISTENING) {
                // Đang nghe (Red Orb)
                tft.fillRect(0, 190, 240, 25, ILI9341_BLACK);
                tft.setTextSize(2);
                tft.setTextColor(ILI9341_RED);
                tft.setCursor(55, 195);
                tft.print("Listening...");
                drawAIOrb(ILI9341_RED);
            }
            else if (g_aiState == AI_THINKING) {
                // Đang suy nghĩ (Purple Orb)
                tft.fillRect(0, 190, 240, 25, ILI9341_BLACK);
                tft.setTextSize(2);
                tft.setTextColor(0xF81F); // Magenta/Purple
                tft.setCursor(60, 195);
                tft.print("Thinking...");
                drawAIOrb(0xF81F);
            }
            else if (g_aiState == AI_SPEAKING) {
                // Đang nói (Green Orb)
                tft.fillRect(0, 190, 240, 25, ILI9341_BLACK);
                tft.setTextSize(2);
                tft.setTextColor(ILI9341_GREEN);
                tft.setCursor(65, 195);
                tft.print("Speaking...");
                drawAIOrb(ILI9341_GREEN);
            }
        }
    
    xSemaphoreGive(tftMutex);
}



// ── drawRecordingState ───────────────────────────────────────
void drawRecordingState(bool recording) {
    if (!g_screenOn) return;
    if (xSemaphoreTake(tftMutex, pdMS_TO_TICKS(50))) {
        if (recording) {
            // Khi bắt đầu thu âm: Orb chuyển đỏ, in chữ Listening
            drawAIOrb(ILI9341_RED);
            
            tft.fillRect(0, 190, 240, 25, ILI9341_BLACK);
            tft.setTextSize(2);
            tft.setTextColor(ILI9341_RED);
            tft.setCursor(55, 195);
            tft.print("Listening...");
            
            // Xóa khung chat cũ để cbi cho câu mới
            tft.fillRect(0, 215, 240, 95, ILI9341_BLACK);
            last_ai_response = ""; // Reset để đảm bảo updateUI sẽ vẽ lại
        } else {
            // Khi ngưng thu âm (đang chờ API xử lý): Orb chuyển vàng/tím, in chữ Thinking
            drawAIOrb(ILI9341_PURPLE);
            
            tft.fillRect(0, 190, 240, 25, ILI9341_BLACK);
            tft.setTextSize(2);
            tft.setTextColor(ILI9341_PURPLE);
            tft.setCursor(60, 195);
            tft.print("Thinking...");
        }
        xSemaphoreGive(tftMutex);
    }
}

// ── checkNightMode ───────────────────────────────────────────
void checkNightMode() {
    if (!g_timeSynced) return;

    // Chỉ ngủ khi đã hết thời gian chờ SCREEN_TIMEOUT_MS
    if (millis() - g_lastTouchTime < SCREEN_TIMEOUT_MS) return;

    struct tm timeinfo;
    if (!getLocalTime(&timeinfo, 50)) return;

    if (timeinfo.tm_hour >= 22 || timeinfo.tm_hour < 8) {
        Serial.println("[SLEEP] Night Mode — vào Deep Sleep!");

        // Tắt màn hình
        ledcWrite(TFT_BL_PIN, 0);
        tft.sendCommand(ILI9341_SLPIN);
        delay(120);

        if (out) out->stop();

        // Tính thời gian ngủ tới 8h sáng hôm sau
        long h2s = (timeinfo.tm_hour >= 22)
                   ? (24 - timeinfo.tm_hour + 8)
                   : (8  - timeinfo.tm_hour);
        long sleepSec = h2s * 3600L
                        - timeinfo.tm_min * 60L
                        - timeinfo.tm_sec;
        if (sleepSec <= 0 || sleepSec > 36000L) sleepSec = 3600;

        Serial.printf("[SLEEP] Wake sau %ld giây\n", sleepSec);

        // Ngắt hẳn WiFi để tiết kiệm triệt để trước khi vào Deep Sleep
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);

        // Chỉ đặt báo thức theo giờ (Timer Wakeup), KHÔNG CẦN đụng chạm gọi dậy
        esp_sleep_enable_timer_wakeup(sleepSec * 1000000ULL);
        esp_deep_sleep_start();
    }
}
