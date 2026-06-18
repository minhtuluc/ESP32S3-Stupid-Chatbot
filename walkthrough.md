# Hoàn tất Triển khai: AI Chatbot (Gemini 1.5) bằng INMP441

Tôi đã hoàn tất việc lập trình và tích hợp tính năng **Push-to-Talk AI Chatbot** vào bộ khung Smart Dashboard hiện tại của bạn. Dự án giờ đây đã được nâng cấp với "bộ não" cực mạnh từ Google Gemini!

## 1. Sơ đồ đấu nối INMP441
Bạn vui lòng đấu nối module INMP441 vào mạch ESP32-S3 theo sơ đồ sau (đã được định nghĩa trong `config.h`):

| Chân INMP441 | Chân ESP32-S3 | Chú thích |
| :--- | :--- | :--- |
| **VDD** | 3.3V | Cấp nguồn |
| **GND** | GND | Mass |
| **L/R** | GND | Nối xuống GND để thu âm kênh Trái (Left Channel) |
| **WS** | GPIO 42 | Word Select (LRC) |
| **SCK** | GPIO 41 | Serial Clock (BCLK) |
| **SD** | GPIO 2 | Serial Data (DIN) |

## 2. Thiết lập API Key
Để mạch có thể gọi được AI, bạn cần điền API Key của Google Gemini vào file `config.h`.

1. Truy cập [Google AI Studio](https://aistudio.google.com/app/apikey) để tạo một API Key (Miễn phí).
2. Mở file [config.h](file:///c:/Users/tumin/OneDrive/Documents/Arduino/Mã nguồn ESP32/v8/config.h) trong project của bạn.
3. Tìm dòng `#define GEMINI_API_KEY "YOUR_GEMINI_API_KEY_HERE"` (Khoảng dòng 43).
4. Thay chữ `YOUR_GEMINI_API_KEY_HERE` bằng mã API của bạn.

> [!WARNING]
> Tuyệt đối không chia sẻ API Key này lên các kho chứa mã nguồn mở (như Github) để tránh bị lạm dụng hạn mức.

## 3. Cách sử dụng (Push-to-Talk)

1. **Biểu tượng Micro:** Trên màn hình chính, bên cạnh cụm hiển thị Nhiệt độ, bạn sẽ thấy một nút hình chữ nhật có chữ **MIC**.
2. **Ghi âm:** Nhấn và **GIỮ** ngón tay vào nút MIC đó. Nút sẽ chuyển sang màu Đỏ kèm dòng chữ **REC**. Bạn hãy nói câu lệnh của mình vào micro INMP441 (Ví dụ: *"Nói cho tôi biết về thuyết tương đối trong 2 câu"*).
3. **Gửi và Chờ:** Khi nói xong, hãy **THẢ** ngón tay ra khỏi màn hình. Hệ thống sẽ:
   - Tự động đóng gói file WAV.
   - Nén sang định dạng Base64.
   - Xin khóa mạng (`networkMutex`) và đẩy thẳng lên Gemini 1.5 Flash.
   - Khi Gemini trả về câu trả lời, mạch sẽ gọi API Google TTS và phát ra loa MAX98357.

## 4. Kiểm tra Lỗi (Debug)
- Nếu bạn thấy nút ghi âm có hoạt động, thả ra nhưng loa không nói gì: Hãy mở **Serial Monitor (Baudrate 115200)**. Quá trình đóng gói Base64 và HTTP Post sẽ được in chi tiết ra cửa sổ này.
- Mạch đã được thiết kế sử dụng PSRAM để bọc Base64. Nếu file log báo "KHÔNG ĐỦ RAM", nghĩa là bạn nói một câu quá dài (hiện tại giới hạn ở 10 giây ghi âm để chống tràn RAM) hoặc bo mạch của bạn chưa bật chế độ PSRAM trong Arduino IDE.
- Hãy nhớ vào menu **Tools -> PSRAM -> OPI PSRAM** (hoặc QSPI tùy bo mạch) trước khi bấm Upload để mạch có thêm bộ nhớ nhé!
