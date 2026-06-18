#include "weather.h"

// ── timeavailable ────────────────────────────────────────────
void timeavailable(struct timeval* t) {
    Serial.println("[NTP] Đã đồng bộ thời gian!");
    g_timeSynced = true;
}

// ── getWeatherDesc ───────────────────────────────────────────
String getWeatherDesc(int code) {
    if (code == 0)                           return "Troi nang";
    if (code >= 1  && code <= 3)             return "Co may";
    if (code == 45 || code == 48)            return "Suong mu";
    if (code >= 51 && code <= 55)            return "Mua phun";
    if (code >= 61 && code <= 65)            return "Mua rao";
    if (code >= 71 && code <= 75)            return "Tuyet roi";
    if (code >= 80 && code <= 82)            return "Mua lon";
    if (code == 95 || code == 96 || code == 99) return "Co bao";
    return "Dang cap nhat";
}

// ── fetchOnlineWeather ───────────────────────────────────────
void fetchOnlineWeather() {
    if (WiFi.status() != WL_CONNECTED) return;

    if (xSemaphoreTake(networkMutex, pdMS_TO_TICKS(10000))) {
        HTTPClient http;

        // --- Thời tiết từ Open-Meteo ---
        http.begin("http://api.open-meteo.com/v1/forecast"
                   "?latitude=21.0825&longitude=105.7958&current_weather=true");
        int code = http.GET();
        if (code == HTTP_CODE_OK) {
            String payload = http.getString();
            int currentIdx = payload.indexOf("\"current_weather\"");
            if (currentIdx > 0) {
                int tempIdx = payload.indexOf("\"temperature\"", currentIdx);
                if (tempIdx > 0) {
                    int colonIdx = payload.indexOf(":", tempIdx);
                    int commaIdx = payload.indexOf(",", tempIdx);
                    if (colonIdx > 0 && commaIdx > colonIdx)
                        g_onlineTemp = payload.substring(colonIdx + 1, commaIdx).toFloat();
                }
                int weatherIdx = payload.indexOf("\"weathercode\"", currentIdx);
                if (weatherIdx > 0) {
                    int colonIdx = payload.indexOf(":", weatherIdx);
                    int commaIdx = payload.indexOf(",", weatherIdx);
                    int braceIdx = payload.indexOf("}", weatherIdx);
                    int endIdx   = commaIdx;
                    if (commaIdx == -1) endIdx = braceIdx;
                    else if (braceIdx != -1 && braceIdx < commaIdx) endIdx = braceIdx;
                    if (colonIdx > 0 && endIdx > colonIdx)
                        g_weatherCode = payload.substring(colonIdx + 1, endIdx).toInt();
                }
                g_apiStatus = 200;
                Serial.printf("[ONLINE] Nhiệt độ Ciputra: %.1f, Mã: %d\n",
                              g_onlineTemp, g_weatherCode);
            } else {
                g_apiStatus = -1;
                Serial.println("[ONLINE] Lỗi: Không tìm thấy block current_weather");
            }
        } else {
            g_apiStatus = code;
            Serial.printf("[ONLINE] Lỗi HTTP: %d\n", code);
        }
        http.end();

        // --- AQI từ Air Quality API ---
        http.begin("http://air-quality-api.open-meteo.com/v1/air-quality"
                   "?latitude=21.0825&longitude=105.7958&current=us_aqi");
        int aqiCode = http.GET();
        if (aqiCode == HTTP_CODE_OK) {
            String payload  = http.getString();
            int currentIdx  = payload.indexOf("\"current\"");
            if (currentIdx > 0) {
                int aqiIdx = payload.indexOf("\"us_aqi\"", currentIdx);
                if (aqiIdx > 0) {
                    int colonIdx = payload.indexOf(":", aqiIdx);
                    int commaIdx = payload.indexOf(",", aqiIdx);
                    int braceIdx = payload.indexOf("}", aqiIdx);
                    int endIdx   = commaIdx;
                    if (commaIdx == -1) endIdx = braceIdx;
                    else if (braceIdx != -1 && braceIdx < commaIdx) endIdx = braceIdx;
                    if (colonIdx > 0 && endIdx > colonIdx)
                        g_onlineAQI = payload.substring(colonIdx + 1, endIdx).toInt();
                }
            }
            Serial.printf("[ONLINE] AQI: %d\n", g_onlineAQI);
        }
        http.end();
        
        xSemaphoreGive(networkMutex);
    } else {
        Serial.println("[ONLINE] Lỗi: Không lấy được networkMutex");
    }
}
