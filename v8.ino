// ============================================================
//  SMART DASHBOARD THỜI TIẾT — ESP32-S3  v4.0
//  Hardware:
//    XPT2046   → T_CS→GPIO47, T_IRQ→GPIO4, SPI chung TFT
//    MAX98357  → LRC→GPIO15, BCLK→GPIO16, DIN→GPIO17 (5V)
//    TFT SPI   → CS=10, RST=8, DC=9, MOSI=11, SCK=12, MISO=13
//    TFT LED   → GPIO21 (PWM ledcWrite — 8bit — điều khiển độ sáng)
//
//  Cấu trúc file:
//    config.h   — pin definitions, constants
//    globals.h  — extern declarations, shared includes
//    display.*  — drawStaticLayout(), updateUI(), checkNightMode()
//    weather.*  — fetchOnlineWeather(), getWeatherDesc(), timeavailable()
//    audio.*    — audioTask(), urlEncode(), buildAnnouncementText()
//    sensors.*  — touchMonitorTask(), touchISR()
// ============================================================

#include "globals.h"
#include "display.h"
#include "weather.h"
#include "audio.h"
#include "sensors.h"
#include "ai_chatbot.h"
#include <ArduinoOTA.h>

// ── Định nghĩa đối tượng toàn cục (extern trong globals.h) ──
MyILI9341            tft(TFT_CS, TFT_DC, TFT_RST);
XPT2046_Touchscreen  ts(TOUCH_CS_PIN, TOUCH_IRQ_PIN);
WebServer            webServer(80);
AudioOutputI2S*      out = nullptr;

SemaphoreHandle_t  tftMutex;
SemaphoreHandle_t  networkMutex;
EventGroupHandle_t systemEvents;

bool                   g_timeSynced    = false;
volatile unsigned long g_lastTouchTime = 0;
volatile unsigned long g_lastAudioTime = 0;
bool                   g_screenOn      = true;

float         g_onlineTemp      = 0.0f;
int           g_weatherCode     = -1;
int           g_onlineAQI       = -1;
int           g_apiStatus       = 0;
unsigned long g_lastWeatherFetch = 0;

bool          g_isRecording     = false;
String        g_aiResponse      = "";
volatile AIState g_aiState      = AI_IDLE;

int   last_minute  = -1;
float last_on_temp = -999.0f;

// ── setup ────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    Serial.println("\n[BOOT] Smart Dashboard v4.0");

    // FreeRTOS primitives
    tftMutex     = xSemaphoreCreateMutex();
    networkMutex = xSemaphoreCreateMutex();
    systemEvents = xEventGroupCreate();
    if (!tftMutex || !networkMutex || !systemEvents) {
        Serial.println("[FATAL] FreeRTOS init fail — khởi động lại!");
        ESP.restart();
    }
    Serial.println("[INIT] FreeRTOS OK");

    // LittleFS
    if (!LittleFS.begin(true))
        Serial.println("[INIT] LittleFS đã format lại");
    else
        Serial.println("[INIT] LittleFS OK");

    // Deselect touch controller TRƯỚC KHI init SPI — tránh XPT2046 chiếm bus
    pinMode(TOUCH_CS_PIN, OUTPUT);
    digitalWrite(TOUCH_CS_PIN, HIGH);

    // TFT — Gọi SPI.begin() thủ công trước tft.begin() tránh crash trên Core 3.x
    // SỬA LỖI: BẮT BUỘC phải truyền -1 vào chân SS, nếu truyền TFT_CS, 
    // phần cứng SPI sẽ tự động kéo TFT_CS xuống khi giao tiếp với Touch, gây nhiễu bus!
    SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, -1);
    Serial.println("[INIT] SPI.begin() OK");

    tft.begin();
    tft.setRotation(3);
    tft.forcePortraitDimensions();  // Ép kích thước 240x320 tránh clipping
    tft.fillScreen(ILI9341_BLACK);
    Serial.println("[INIT] TFT ILI9341 OK");

    // Đèn nền — ledcAttach (ESP32 Core ≥ 3.x)
    ledcAttach(TFT_BL_PIN, 5000, 8);
    ledcWrite(TFT_BL_PIN, TFT_BL_DUTY);
    Serial.println("[INIT] Backlight OK");

    // Touch XPT2046 — dùng chung SPI bus với TFT
    ts.begin(SPI);           // truyền SPI đã init
    ts.setRotation(3);       // khớp rotation TFT
    pinMode(TOUCH_IRQ_PIN, INPUT_PULLUP);
    g_lastTouchTime = millis();   // giữ màn hình sáng khi boot
    Serial.println("[INIT] Touch XPT2046 OK");

    drawStaticLayout();

    // WiFi — hiển thị trạng thái lên màn hình
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.print("[WIFI] Đang kết nối");

    if (xSemaphoreTake(tftMutex, pdMS_TO_TICKS(100))) {
        tft.setTextSize(2);
        tft.setTextColor(ILI9341_YELLOW);
        tft.setCursor(65, 195); // In ở vị trí chữ Thinking, không đè lên Orb
        tft.print("WiFi...");
        xSemaphoreGive(tftMutex);
    }

    unsigned long wifiStart = millis();
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
        if (millis() - wifiStart > 30000UL) {
            Serial.println("\n[WIFI] Timeout 30s — khởi động lại!");
            ESP.restart();
        }
    }
    Serial.printf("\n[WIFI] OK — IP: %s\n", WiFi.localIP().toString().c_str());

    // Cập nhật lại toàn bộ giao diện cho sạch sẽ (cập nhật IP thật ở Footer)
    drawStaticLayout();

    // Khởi tạo ArduinoOTA để nạp code qua mạng
    ArduinoOTA.setHostname("ESP32-AI-Chatbot");
    ArduinoOTA.begin();
    Serial.println("[INIT] ArduinoOTA OK");

    // Fetch thời tiết ngay lần đầu
    xEventGroupSetBits(systemEvents, EV_WEATHER_REQUEST);

    // NTP
    sntp_set_time_sync_notification_cb(timeavailable);
    configTime(0, 0, NTP_SERVER1, NTP_SERVER2);
    setenv("TZ", TIME_ZONE, 1);
    tzset();
    Serial.println("[INIT] NTP configured");

    // Web API — JSON endpoint
    webServer.on("/", []() {
        String json = "{\"onlineTemp\":" + String(g_onlineTemp, 2)
                    + ",\"weatherCode\":" + String(g_weatherCode)
                    + ",\"aqi\":"         + String(g_onlineAQI)
                    + ",\"ip\":\""        + WiFi.localIP().toString() + "\"}";
        webServer.send(200, "application/json", json);
    });
    webServer.begin();
    Serial.println("[INIT] Web API OK");

    // Chỉ kích hoạt interrupt cho Touch sau khi WiFi đã kết nối ổn định và chuẩn bị chạy Task
    attachInterrupt(digitalPinToInterrupt(TOUCH_IRQ_PIN), touchISR, FALLING);
    Serial.println("[INIT] Touch IRQ Interrupt Activated");

    // FreeRTOS tasks
    xTaskCreatePinnedToCore(audioTask,        "AudioTask",  8192, NULL, 1, NULL, 1);
    xTaskCreatePinnedToCore(touchMonitorTask, "TouchTask",  4096, NULL, 1, NULL, 0);
    xTaskCreatePinnedToCore(aiTask,           "AiTask",    16384, NULL, 1, NULL, 1);

    Serial.println("[BOOT] Xong — Smart Dashboard v4.0 running!\n");
}

// ── loop ─────────────────────────────────────────────────────
void loop() {
    if (xSemaphoreTake(networkMutex, pdMS_TO_TICKS(10))) {
        ArduinoOTA.handle();
        webServer.handleClient();
        xSemaphoreGive(networkMutex);
    }
    updateUI();
    checkNightMode();
    delay(50);
}
