#include "ai_chatbot.h"
#include "config.h"
#include <LittleFS.h>
#include <driver/i2s_std.h>

static i2s_chan_handle_t rx_handle = NULL;
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// Bảng Base64 Encoding
static const char b64_table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

String base64Encode(const uint8_t* data, size_t length) {
    String encoded = "";
    encoded.reserve(((length + 2) / 3) * 4);
    for (size_t i = 0; i < length; i += 3) {
        uint32_t octet_a = i < length ? data[i] : 0;
        uint32_t octet_b = i + 1 < length ? data[i + 1] : 0;
        uint32_t octet_c = i + 2 < length ? data[i + 2] : 0;
        uint32_t triple = (octet_a << 0x10) + (octet_b << 0x08) + octet_c;
        encoded += b64_table[(triple >> 3 * 6) & 0x3F];
        encoded += b64_table[(triple >> 2 * 6) & 0x3F];
        encoded += b64_table[(triple >> 1 * 6) & 0x3F];
        encoded += b64_table[(triple >> 0 * 6) & 0x3F];
    }
    // Paddings
    if (length % 3 == 1) {
        encoded[encoded.length() - 1] = '=';
        encoded[encoded.length() - 2] = '=';
    } else if (length % 3 == 2) {
        encoded[encoded.length() - 1] = '=';
    }
    return encoded;
}

void writeWavHeader(File& file, uint32_t dataSize) {
    uint8_t header[44] = {
        'R', 'I', 'F', 'F',
        0, 0, 0, 0, // Kích thước file (dataSize + 36)
        'W', 'A', 'V', 'E',
        'f', 'm', 't', ' ',
        16, 0, 0, 0, // Kích thước fmt chunk
        1, 0,        // Định dạng PCM
        1, 0,        // Số kênh (1)
        0x80, 0x3E, 0x00, 0x00, // Sample rate (16000)
        0x00, 0x7D, 0x00, 0x00, // Byte rate (16000 * 2 = 32000)
        2, 0,        // Block align
        16, 0,       // Bits per sample (16)
        'd', 'a', 't', 'a',
        0, 0, 0, 0   // dataSize
    };
    uint32_t fileSize = dataSize + 36;
    header[4] = fileSize & 0xFF;
    header[5] = (fileSize >> 8) & 0xFF;
    header[6] = (fileSize >> 16) & 0xFF;
    header[7] = (fileSize >> 24) & 0xFF;

    header[40] = dataSize & 0xFF;
    header[41] = (dataSize >> 8) & 0xFF;
    header[42] = (dataSize >> 16) & 0xFF;
    header[43] = (dataSize >> 24) & 0xFF;

    file.seek(0);
    file.write(header, 44);
}

void initI2SMic() {
    // Giải phóng các chân 41, 42 khỏi chức năng JTAG mặc định của ESP32-S3
    gpio_reset_pin((gpio_num_t)I2S_MIC_SCK);
    gpio_reset_pin((gpio_num_t)I2S_MIC_WS);
    gpio_reset_pin((gpio_num_t)I2S_MIC_SD);

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG((i2s_port_t)I2S_MIC_PORT, I2S_ROLE_MASTER);
    esp_err_t err = i2s_new_channel(&chan_cfg, NULL, &rx_handle);
    if (err != ESP_OK) {
        Serial.printf("[AI] Lỗi tạo kênh I2S: %d\n", err);
        return;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = (gpio_num_t)I2S_MIC_SCK,
            .ws = (gpio_num_t)I2S_MIC_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = (gpio_num_t)I2S_MIC_SD,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false
            }
        }
    };
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;

    err = i2s_channel_init_std_mode(rx_handle, &std_cfg);
    if (err != ESP_OK) {
        Serial.printf("[AI] Lỗi init std mode I2S: %d\n", err);
    }
}

void aiTask(void* parameter) {
    initI2SMic();

    for (;;) {
        // Chờ tín hiệu ghi âm
        xEventGroupWaitBits(systemEvents, EV_RECORD_START, pdTRUE, pdFALSE, portMAX_DELAY);
        Serial.println("[AI] Bắt đầu ghi âm...");
        
        i2s_channel_enable(rx_handle);

        File recFile = LittleFS.open("/rec.wav", FILE_WRITE);
        if (!recFile) {
            Serial.println("[AI] Lỗi mở file rec.wav!");
            i2s_channel_disable(rx_handle);
            continue;
        }

        // Chừa chỗ cho header
        uint8_t dummyHeader[44] = {0};
        recFile.write(dummyHeader, 44);

        uint32_t totalDataSize = 0;
        size_t bytesRead = 0;
        uint8_t i2sData[1024];

        unsigned long startTime = millis();
        int16_t maxAmplitude = 0; // Biến lưu biên độ âm thanh lớn nhất để debug
        
        // Ghi tối đa 10 giây hoặc tới khi EV_RECORD_STOP
        while (g_isRecording && (millis() - startTime < 10000)) {
            i2s_channel_read(rx_handle, i2sData, sizeof(i2sData), &bytesRead, portMAX_DELAY);
            if (bytesRead > 0) {
                int numSamples = bytesRead / 4; // I2S đọc 32-bit (4 bytes/sample)
                int32_t* samples32 = (int32_t*)i2sData;
                int16_t samples16[256]; // sizeof(i2sData) là 1024 -> max 256 samples
                
                for (int i = 0; i < numSamples; i++) {
                    // Dịch phải 14 bit để đưa dải âm thanh 24-bit của INMP441 về 16-bit chuẩn
                    // (Có tác dụng khuếch đại nhẹ âm lượng x4 so với dịch 16 bit)
                    int32_t sample = samples32[i] >> 14; 
                    
                    // Clamp (Giới hạn) để không bị tràn số nguyên 16-bit (gây tiếng rít)
                    if (sample > 32767) sample = 32767;
                    if (sample < -32768) sample = -32768;
                    
                    samples16[i] = (int16_t)sample;
                    
                    int16_t val = abs(samples16[i]);
                    if (val > maxAmplitude) maxAmplitude = val;
                }
                
                size_t writeBytes = numSamples * 2; // Ghi ra file WAV dưới dạng 16-bit (2 bytes/sample)
                recFile.write((uint8_t*)samples16, writeBytes);
                totalDataSize += writeBytes;
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        i2s_channel_disable(rx_handle);
        
        // Cập nhật header
        writeWavHeader(recFile, totalDataSize);
        recFile.close();
        Serial.printf("[AI] Đã lưu file WAV %d bytes. Biên độ Volume Max: %d\n", totalDataSize + 44, maxAmplitude);

        // (Đã loại bỏ code in Volume ra màn hình để bảo toàn giao diện Chatbot)

        // --- Gửi lên Gemini API ---
        Serial.println("[AI] Đang xử lý Audio gửi cho Gemini...");
        
        recFile = LittleFS.open("/rec.wav", FILE_READ);
        if (!recFile) {
            g_aiResponse = "Lỗi đọc file ghi âm!";
            g_aiState = AI_IDLE;
            continue;
        }
        
        uint32_t fileSize = recFile.size();
        
        // SỬA LỖI: Kiểm tra dung lượng trước khi cấp phát bộ nhớ để tránh Memory Leak!
        // Giới hạn 10000 bytes tương đương khoảng 0.3 giây âm thanh.
        if (fileSize < 10000) { 
            Serial.printf("[AI] Âm thanh quá ngắn (%d bytes), bỏ qua!\n", fileSize);
            recFile.close();
            g_aiResponse = "Âm thanh quá ngắn, vui lòng nói lại!";
            g_aiState = AI_IDLE;
            continue;
        }

        uint8_t* fileBuffer = NULL;
        // Thử cấp phát trên PSRAM, nếu không có thì RAM thường
        if (psramFound()) {
            fileBuffer = (uint8_t*)ps_malloc(fileSize);
        } else {
            fileBuffer = (uint8_t*)malloc(fileSize);
        }

        if (fileBuffer == NULL) {
            Serial.println("[AI] KHÔNG ĐỦ RAM ĐỂ LOAD FILE WAV!");
            recFile.close();
            g_aiResponse = "Lỗi thiết bị: Không đủ RAM!";
            g_aiState = AI_IDLE;
            continue;
        }
        
        recFile.read(fileBuffer, fileSize);
        recFile.close();

        String base64Audio = base64Encode(fileBuffer, fileSize);
        if (psramFound()) free(fileBuffer); else free(fileBuffer);
        
        String payload = "{\"system_instruction\": {\"parts\": [{\"text\": \"" + String(AI_PERSONALITY) + "\"}]}, \"contents\": [{\"parts\": [{\"text\": \"Nghe kỹ file âm thanh sau và trả lời câu hỏi/yêu cầu trong đó.\"}, {\"inline_data\": {\"mime_type\": \"audio/wav\", \"data\": \"" + base64Audio + "\"}}]}]}";
        base64Audio = ""; // Giải phóng bộ nhớ chuỗi tạm

        if (xSemaphoreTake(networkMutex, pdMS_TO_TICKS(30000))) {
            WiFiClientSecure secClient;
            secClient.setInsecure();
            HTTPClient http;
            // Sử dụng model Gemini 3.5 Flash (Model khả dụng trên tài khoản của bạn)
            String url = "https://generativelanguage.googleapis.com/v1beta/models/gemini-3.1-flash-lite:generateContent?key=";
            url += GEMINI_API_KEY;

            http.begin(static_cast<NetworkClient&>(secClient), url);
            http.addHeader("Content-Type", "application/json");
            http.setTimeout(25000);

            Serial.println("[AI] Đang POST lên Gemini API...");
            int code = http.POST(payload);
            if (code == HTTP_CODE_OK) {
                String response = http.getString();
                // Phân tích tay JSON đơn giản để lấy nội dung (giảm thư viện)
                int startIdx = response.indexOf("\"text\": \"");
                if (startIdx > 0) {
                    startIdx += 9;
                    int endIdx = response.indexOf("\"", startIdx);
                    if (endIdx > 0) {
                        g_aiResponse = response.substring(startIdx, endIdx);
                        // Thay thế các ký tự thoát \n nếu có
                        g_aiResponse.replace("\\n", " ");
                        Serial.println("[AI] Gemini trả lời: " + g_aiResponse);
                        
                        // Kích hoạt phát giọng nói!
                        xEventGroupSetBits(systemEvents, EV_AUDIO_REQUEST);
                    } else {
                        Serial.println("[AI] Lỗi: Không tìm thấy dấu nháy đóng JSON Gemini!");
                        g_aiResponse = "Lỗi: Phản hồi không hợp lệ!";
                        g_aiState = AI_IDLE;
                    }
                } else {
                    Serial.println("[AI] Lỗi: Không parse được JSON Gemini!");
                    g_aiResponse = "Lỗi: Không đọc được phản hồi từ AI!";
                    g_aiState = AI_IDLE;
                }
            } else {
                Serial.printf("[AI] Lỗi HTTP Gemini: %d\n", code);
                if (code > 0) Serial.println(http.getString());
                g_aiResponse = "Lỗi kết nối AI: " + String(code);
                g_aiState = AI_IDLE;
            }
            http.end();
            xSemaphoreGive(networkMutex);
        } else {
            Serial.println("[AI] Timeout/Lỗi lấy networkMutex");
            g_aiResponse = "Lỗi: Không kết nối được mạng!";
            g_aiState = AI_IDLE;
        }
    }
}
