#pragma once
// ============================================================
//  GLOBALS — shared includes + extern declarations
//  Thứ tự include QUAN TRỌNG:
//    1. Arduino.h
//    2. WiFi.h
//    3. WiFiClientSecure.h
//    4. Các thư viện khác
// ============================================================

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <AudioGeneratorMP3.h>
#include <AudioFileSourceLittleFS.h>
#include <AudioFileSourceID3.h>
#include <AudioOutputI2S.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>
#include <SPI.h>
#include <time.h>
#include <sntp.h>

#include "config.h"

// ── Custom TFT class ────────────────────────────────────────
class MyILI9341 : public Adafruit_ILI9341 {
public:
    MyILI9341(int8_t _CS, int8_t _DC, int8_t _RST = -1)
        : Adafruit_ILI9341(_CS, _DC, _RST) {}
    void forcePortraitDimensions() {
        _width  = 240;
        _height = 320;
    }
};

// ── Đối tượng phần cứng ─────────────────────────────────────
extern MyILI9341            tft;
extern XPT2046_Touchscreen  ts;
extern WebServer       webServer;
extern AudioOutputI2S*      out;

// ── FreeRTOS primitives ──────────────────────────────────────
extern SemaphoreHandle_t  tftMutex;

// ── State Machine ───────────────────────────────────────────
enum AIState {
    AI_IDLE,
    AI_LISTENING,
    AI_THINKING,
    AI_SPEAKING
};
extern volatile AIState g_aiState;
extern SemaphoreHandle_t  networkMutex;
extern EventGroupHandle_t systemEvents;

// ── Trạng thái hệ thống ─────────────────────────────────────
extern bool                   g_timeSynced;
extern volatile unsigned long g_lastTouchTime;
extern volatile unsigned long g_lastAudioTime;
extern bool                   g_screenOn;

// ── Dữ liệu thời tiết online ────────────────────────────────
extern float          g_onlineTemp;
extern int            g_weatherCode;
extern int            g_onlineAQI;
extern int            g_apiStatus;
extern unsigned long  g_lastWeatherFetch;

// ── Dirty-flag UI ────────────────────────────────────────────
extern int   last_minute;
extern float last_on_temp;

// ── AI Chatbot ──────────────────────────────────────────────
extern bool   g_isRecording;
extern String g_aiResponse;
