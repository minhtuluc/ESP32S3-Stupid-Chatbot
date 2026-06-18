# Phương án Tích hợp Chatbot AI vào ESP-BOX / Smart Dashboard

Tài liệu này phác thảo giải pháp kỹ thuật để bổ sung tính năng trợ lý ảo (Voice Assistant) cho dự án Smart Dashboard bằng module Micro I2S INMP441.

## 1. Mục tiêu
- Kích hoạt bằng giọng nói (Wake Word) hoặc bằng nút bấm trên màn hình cảm ứng.
- Thu âm người dùng thông qua micro INMP441.
- Chuyển đổi giọng nói thành văn bản (Speech-to-Text - STT).
- Gọi API của OpenAI (ChatGPT) hoặc Google (Gemini) để xử lý logic chatbot.
- Phát câu trả lời qua hệ thống loa hiện tại (MAX98357) thông qua Text-to-Speech (TTS).

## 2. Thiết kế Phần cứng
- **Vi điều khiển:** ESP32-S3 (có đủ bộ nhớ RAM/PSRAM và 2 bộ I2S độc lập).
- **Loa (Audio Out):** MAX98357 sử dụng `I2S_NUM_0`.
  - BCLK: GPIO16
  - LRC: GPIO15
  - DIN: GPIO17
- **Micro (Audio In):** INMP441 sử dụng `I2S_NUM_1`.
  - SCK/BCLK: Chọn 1 chân GPIO trống (VD: GPIO41)
  - WS/LRC: Chọn 1 chân GPIO trống (VD: GPIO42)
  - SD/DIN: Chọn 1 chân GPIO trống (VD: GPIO2)
  - L/R: Nối GND (Kênh trái)

## 3. Kiến trúc Phần mềm
Có hai hướng thực thi:

### Phương án A: Code trực tiếp trên nền tảng Arduino (Nâng cấp `v8.ino`)
- **Quy trình:**
  1. Thêm nút "Microphone" lên giao diện `drawStaticLayout()`.
  2. Khi người dùng nhấn giữ nút, ESP32 đọc dữ liệu từ I2S1 (INMP441) và ghi vào một bộ đệm (buffer) trên RAM.
  3. Khi nhả nút, dùng thư viện `HTTPClient` gửi gói dữ liệu định dạng WAV lên OpenAI Whisper API (STT).
  4. Nhận kết quả Text, tiếp tục tạo HTTP POST request đến OpenAI Chat Completions API.
  5. Lấy phản hồi Text từ chatbot và truyền vào hệ thống Google TTS đã có sẵn (`audio.cpp`) để phát âm thanh.
- **Ưu điểm:** Dễ tích hợp ngay vào code hiện tại, ít thay đổi thư viện cốt lõi.
- **Nhược điểm:** Không gọi được rảnh tay (cần chạm màn hình).

### Phương án B: Chuyển sang sử dụng ESP-IDF và thư viện ESP-SR
- **Quy trình:**
  1. Xây dựng lại dự án bằng bộ khung ESP-IDF (C framework của Espressif).
  2. Tích hợp `esp-sr` (Speech Recognition) để chạy AI ngoại tuyến phát hiện Wake Word ("Hey ESP").
  3. Kết hợp hệ thống AEC (Acoustic Echo Cancellation) giúp micro lọc tạp âm từ chính loa đang phát.
  4. Đẩy luồng âm thanh liên tục qua API của OpenAI bằng Websocket để có phản hồi siêu nhanh (real-time stream).
- **Ưu điểm:** Chuyên nghiệp, gọi bằng giọng nói không cần chạm (hands-free).
- **Nhược điểm:** Phải đập đi xây lại toàn bộ code Arduino hiện có sang ESP-IDF.

## 4. Các bước tiếp theo để triển khai (Theo Phương án A)
1. Khai báo thêm cấu hình I2S Rx cho INMP441 trong `config.h`.
2. Tạo thêm một Task FreeRTOS (`micTask`) chuyên xử lý việc ghi âm I2S và đẩy lên mảng HTTP buffer.
3. Vẽ thêm nút "Ghi âm" trên màn hình TFT ở góc dưới cùng.
4. Xử lý API key của OpenAI (hoặc Groq/Google) an toàn trong biến cấu hình.
