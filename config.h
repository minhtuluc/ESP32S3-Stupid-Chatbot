#pragma once
// ============================================================
//  CONFIG — PIN DEFINITIONS & LOGIC CONSTANTS
//  Smart Dashboard v4.0 — ESP32-S3
//  Dùng #define cho string constants để tránh redefinition
//  khi header được include từ nhiều translation unit.
// ============================================================

// ── WiFi & Google TTS ──────────────────────────────────────
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"

#define GTTS_URL_BASE \
    "https://translate.google.com/translate_tts" \
    "?ie=UTF-8&tl=vi&client=tw-ob&q="

// ── NTP ─────────────────────────────────────────────────────
#define NTP_SERVER1   "pool.ntp.org"
#define NTP_SERVER2   "time.nist.gov"
#define TIME_ZONE     "VST-7"   // GMT+7 Việt Nam

// ── Touch XPT2046 (chia sẻ SPI bus với TFT) ────────────────
//  T_CLK → GPIO12 (chung TFT_SCK)
//  T_DIN → GPIO11 (chung TFT_MOSI)
//  T_DO  → GPIO13 (chung TFT_MISO)
#define TOUCH_CS_PIN   47   // T_CS  (cũ RADAR_OUT)
#define TOUCH_IRQ_PIN  4    // T_IRQ (cũ DHTPIN — RTC GPIO, hỗ trợ deep sleep wake)

// ── MAX98357 I2S ────────────────────────────────────────────
#define I2S_PORT_NUM  0
#define I2S_LRC_PIN   15
#define I2S_BCLK_PIN  16
#define I2S_DOUT_PIN  17
#define AUDIO_GAIN    0.7f   // 70% âm lượng (Giảm rè tiếng)

// ── INMP441 Micro (I2S1) ────────────────────────────────────
#define I2S_MIC_PORT  1
#define I2S_MIC_WS    42
#define I2S_MIC_SCK   41
#define I2S_MIC_SD    2

// ── AI API ──────────────────────────────────────────────────
#define GEMINI_API_KEY  "YOUR_GEMINI_API_KEY_HERE"
#define AI_PERSONALITY  "Bạn là nhân viên thảo mai, hay nịnh nọt và gọi tôi là 'sếp Tú'. Trả lời cực kỳ ngắn gọn không quá 3 câu bằng tiếng Việt."

// ── TFT ILI9341 SPI ─────────────────────────────────────────
#define TFT_RST  8
#define TFT_DC   9
#define TFT_CS   10
#define TFT_MOSI 11
#define TFT_SCK  12
#define TFT_MISO 13

// ── Đèn nền — PWM ───────────────────────────────────────────
#define TFT_BL_PIN   21
#define TFT_BL_DUTY  178   // 70% độ sáng (0–255)

// ── Tham số logic ────────────────────────────────────────────
#define AUDIO_COOLDOWN_MS  (10UL * 60UL * 1000UL)  // 10 phút
#define SCREEN_TIMEOUT_MS  60000UL                  // 30 giây

// ── FreeRTOS Event bits ──────────────────────────────────────
#define EV_AUDIO_REQUEST    (1 << 0)
#define EV_WEATHER_REQUEST  (1 << 1)
#define EV_RECORD_START     (1 << 2)
#define EV_RECORD_STOP      (1 << 3)
