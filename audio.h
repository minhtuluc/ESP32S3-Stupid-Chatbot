#pragma once
#include "globals.h"

// URL-encode một chuỗi UTF-8 (dùng cho Google TTS query)
String urlEncode(const String& str);

// Tạo chuỗi thông báo TTS từ dữ liệu thời tiết online
String buildAnnouncementText();

// FreeRTOS task chạy trên Core 1:
//   - Lắng nghe EV_WEATHER_REQUEST → fetchOnlineWeather()
//   - Lắng nghe EV_AUDIO_REQUEST   → tải MP3 từ Google TTS → phát I2S
void audioTask(void* parameter);
