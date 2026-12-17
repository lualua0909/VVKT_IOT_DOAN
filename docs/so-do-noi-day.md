# Nối dây mạch thật

![Chân ESP32 đúng thứ tự](so-do-chan-esp32.png)

![Sơ đồ nối dây mạch thật](so-do-noi-day-mach-that.png)

![Sơ đồ nối dây dạng thẳng](so-do-noi-day-thang.png)

Linh kiện: ESP32 DevKit (WROOM-32) cắm trên đế mở rộng, màn đỏ 2,8" ILI9341 có cảm ứng điện trở XPT2046, còi HW-508, camera OV7670.
Dùng dây cái–cái. Rút USB trước khi nối.

Đế mở rộng: gạt jumper **JUMP** sang **3.3V**, khi đó hàng chân đỏ (V) là 3,3 V, hàng đen (G) là GND, hàng vàng là chân tín hiệu.

## Màn hình 2,8" (hàng 14 chân trên cùng)

![ESP32 + màn](so-do-noi-day-man.png)

| Chân màn | Nối vào ESP32 | Ghi chú |
|---|---|---|
| VCC | 3V3 | |
| GND | GND | |
| CS | GPIO 5 | |
| RESET | GPIO 26 | |
| DC | GPIO 27 | |
| SDI(MOSI) | GPIO 23 | |
| SCK | GPIO 18 | |
| LED | 3V3 | đèn nền luôn sáng |
| SDO(MISO) | GPIO 19 | |
| T_CLK | GPIO 18 | chung với SCK |
| T_CS | GPIO 4 | |
| T_DIN | GPIO 23 | chung với SDI |
| T_DO | GPIO 19 | chung với SDO |
| T_IRQ | để trống | |

Chân chung: cắm màn vào một chân vàng, cảm ứng vào chân vàng kế bên của cùng GPIO đó trên đế (đế có nhiều hàng cho mỗi GPIO).
Khe thẻ SD (SD_CS, SD_MOSI...) không dùng.

## Joystick (chỉ dùng nút SW)

| Joystick | ESP32 |
|---|---|
| GND | GND |
| SW | G12 |
| +5V, VRx, VRy | để trống |

Màn không có cảm ứng nên dùng nút SW: nhấn ngắn chuyển khung chọn sang nút kế, nhấn giữ 0,6 s để bấm nút đó. VRx/VRy không nối vì chân ADC1 (G32–G39) đã dành cho camera, chân ADC2 không đọc được khi bật Wi-Fi.

## Còi HW-508

![ESP32 + còi](so-do-noi-day-coi.png)

| Chân còi | Nối vào ESP32 |
|---|---|
| S | GPIO 25 |
| giữa | 3V3 |
| − | GND |

Còi kêu bíp khi chạm màn, kêu khi có cảnh báo làn đường, tốc độ, khoảng cách. Còi không phát được giọng nói.

## Âm thanh và giọng nói

Mic và loa là **trình duyệt** đang mở trang server AI (robot gửi và nhận tiếng qua Wi-Fi), không cần dây. Mạch không dùng Bluetooth vì ESP32 không đủ RAM chạy cùng lúc Wi-Fi và Bluetooth. Chưa mở trang server thì màn hình, bản đồ, cảnh báo vẫn chạy, chỉ không nói chuyện được.

## Camera OV7670

![ESP32 + camera](so-do-noi-day-cam.png)

Hàng 18 chân, cắm vào 3,3 V, **không cắm 5 V**. Trên board ESP32, chân GPIO 36 ghi là **SP**, GPIO 39 ghi là **SN**.

| Chân camera | ESP32 | | Chân camera | ESP32 |
|---|---|---|---|---|
| 3.3V | 3V3 | | D7 | GPIO 34 |
| DGND | GND | | D6 | GPIO 35 |
| SCL | GPIO 22 | | D5 | GPIO 13 |
| SDA | GPIO 21 | | D4 | GPIO 14 |
| VS | GPIO 36 (SP) | | D3 | GPIO 15 |
| HS | GPIO 39 (SN) | | D2 | GPIO 16 |
| PLK | GPIO 33 | | D1 | GPIO 17 |
| XLK | GPIO 32 | | D0 | GPIO 2 |
| RET | 3V3 | | PWDN | GND |

- Module OV7670 không FIFO không có điện trở kéo lên cho SDA/SCL: cắm 2 điện trở 1–10 kΩ (ví dụ 2,2 kΩ đỏ – đỏ – đỏ), G21 lên 3V3 và G22 lên 3V3. Thiếu thì Serial báo `I2C ... timeout` và `ESP_ERR_NOT_SUPPORTED`.

  ![Cắm điện trở kéo lên cho camera](so-do-dien-tro-keo-len.png)
- Nếu nạp code báo lỗi, rút tạm dây D0 (GPIO 2), nạp xong cắm lại.
- Xem ảnh: mở `http://<địa chỉ robot>/camera` (địa chỉ hiện trên màn hình robot), hoặc bấm **Xem camera** trên trang cấu hình. Ảnh xám 160x120, vài khung mỗi giây.
- Camera chỉ bật khi mở trang này. Serial in `Camera OV7670: ok` nếu nhận được camera.
- Cảnh báo làn đường, tốc độ, khoảng cách vẫn là số giả lập ở server, không lấy từ camera này.

## Kiểm tra sau khi nối

1. Nạp code: `cd firmware && pio run -e robot -t upload`, rồi mở `pio device monitor`.
2. Màn sáng và hiện đôi mắt. Màn trắng xoá: kiểm tra CS, DC, RESET, SDI, SCK.
3. Chạm màn phải nghe bíp và Serial in `cham x,y`. Chạm góc trái trên phải ra số gần `0,0`, góc phải dưới gần `319,239`.
   - Ngược trái phải hoặc trên dưới: vào trang cấu hình, mục **Chiều cảm ứng**, chọn Lật ngang, Lật dọc hoặc Lật cả hai.
   - Lệch nhiều (chạm một chỗ, ăn chỗ khác): chỉnh `x_min/x_max/y_min/y_max` trong `firmware/src/main.cpp`.
4. Chạm không phản hồi: kiểm tra T_CS (GPIO 4) và T_DO (GPIO 19).
