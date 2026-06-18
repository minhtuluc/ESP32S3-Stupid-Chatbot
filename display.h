#pragma once
#include "globals.h"

// Vẽ toàn bộ layout tĩnh (đường kẻ, nhãn, footer skeleton)
// Gọi khi: boot, màn hình bật lại sau sleep
void drawStaticLayout();

// Cập nhật các vùng động: đồng hồ, nhiệt độ, thời tiết, radar
// Gọi từ loop() mỗi 50ms — tự bỏ qua nếu màn hình tắt
void updateUI();

// Kiểm tra giờ và vào Deep Sleep 22:00→08:00
// Gọi từ loop() sau updateUI()
void checkNightMode();

void drawRecordingState(bool recording);
