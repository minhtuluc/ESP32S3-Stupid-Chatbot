#include "audio.h"
#include "weather.h"   // fetchOnlineWeather()

// ── urlEncode ────────────────────────────────────────────────
String urlEncode(const String& str) {
    String enc;
    enc.reserve(str.length() * 3);
    for (int i = 0; i < (int)str.length(); i++) {
        unsigned char c = (unsigned char)str[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
             c == '-' || c == '_' || c == '.' || c == '~') {
            enc += (char)c;
        } else if (c == ' ') {
            enc += '+';
        } else {
            char buf[4];
            snprintf(buf, sizeof(buf), "%%%02X", c);
            enc += buf;
        }
    }
    return enc;
}

// ── buildAnnouncementText ────────────────────────────────────
String buildAnnouncementText() {
    if (g_aiResponse.length() > 0) {
        return g_aiResponse;
    }

    // Đã xóa bỏ phần đọc thời tiết mặc định
    return "";
}

// ── audioTask ────────────────────────────────────────────────
void audioTask(void* parameter) {
    for (;;) {
        EventBits_t bits = xEventGroupWaitBits(
            systemEvents,
            EV_AUDIO_REQUEST | EV_WEATHER_REQUEST,
            pdTRUE, pdFALSE, portMAX_DELAY);

        if (bits & EV_WEATHER_REQUEST)
            fetchOnlineWeather();


        if (!(bits & EV_AUDIO_REQUEST)) continue;

        // Tải MP3 từ Google TTS
        String text = buildAnnouncementText();
        if (text.length() == 0) continue; // Bỏ qua nếu không có gì để nói
        
        String url  = String(GTTS_URL_BASE) + urlEncode(text);
        Serial.println("[TTS] URL: " + url);

        int written = 0;
        if (xSemaphoreTake(networkMutex, pdMS_TO_TICKS(15000))) {
            WiFiClientSecure secClient;
            secClient.setInsecure();
            HTTPClient http;
            
            // Cast sang NetworkClient& tương thích ESP32 Core 3.x
            http.begin(static_cast<NetworkClient&>(secClient), url);
            http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
            http.addHeader("User-Agent", "Mozilla/5.0");
            http.setTimeout(15000);

            int code = http.GET();
            if (code != HTTP_CODE_OK) {
                Serial.printf("[TTS] HTTP lỗi: %d\n", code);
                http.end();
                xSemaphoreGive(networkMutex);
                continue;
            }

            File f = LittleFS.open("/tts.mp3", FILE_WRITE);
            if (!f) {
                Serial.println("[TTS] Lỗi ghi LittleFS!");
                http.end();
                xSemaphoreGive(networkMutex);
                continue;
            }
            written = http.writeToStream(&f);
            f.close();
            http.end();
            
            xSemaphoreGive(networkMutex);
        } else {
            Serial.println("[TTS] Lỗi: Không lấy được networkMutex");
            continue;
        }

        if (written <= 0) {
            Serial.println("[TTS] Không có dữ liệu từ HTTP!");
            g_aiState = AI_IDLE;
            continue;
        }
        Serial.printf("[TTS] Đã lưu %d bytes\n", written);

        // Khởi tạo I2S output một lần
        if (out == nullptr) {
            out = new AudioOutputI2S(I2S_PORT_NUM);
            out->SetPinout(I2S_BCLK_PIN, I2S_LRC_PIN, I2S_DOUT_PIN);
            out->SetGain(AUDIO_GAIN);
        }

        // Phát MP3
        AudioFileSourceLittleFS* src    = new AudioFileSourceLittleFS("/tts.mp3");
        AudioFileSourceID3*      id3    = new AudioFileSourceID3(src);
        AudioGeneratorMP3*       mp3gen = new AudioGeneratorMP3();

        if (mp3gen->begin(id3, out)) {
            Serial.println("[TTS] Đang phát...");
            g_aiState = AI_SPEAKING;
            while (mp3gen->isRunning()) {
                if (!mp3gen->loop()) { mp3gen->stop(); break; }
                vTaskDelay(pdMS_TO_TICKS(1));
            }
            Serial.println("[TTS] Phát xong!");
        } else {
            Serial.println("[TTS] MP3 decoder lỗi!");
        }

        g_aiState = AI_IDLE;

        // Giải phóng tài nguyên phát nhạc
        delete mp3gen;
        delete id3;
        delete src;
        out->stop();
    }
}
