# Robot trợ lý trên ô tô (ESP32)

Robot nhỏ gắn táp lô: có đôi mắt biểu cảm, nói chuyện bằng giọng nói, chỉ đường giả lập và cảnh báo làn đường, tốc độ, khoảng cách.

![Màn hình robot](docs/man-hinh-robot.png)

## Cách hoạt động

```
Mic/loa ──► ESP32 ◄── Wi-Fi, WebSocket ──► Server trên Mac ──► OpenRouter (model miễn phí)
            mắt, cảm ứng, bản đồ           Whisper, giọng đọc, camera
```

ESP32 chỉ lo màn hình, mạng và âm thanh. Nhận giọng nói, hỏi AI và đọc câu trả lời đều chạy ở server.

| | Wokwi (giả lập) | Mạch thật |
|---|---|---|
| Mic và loa | Trình duyệt trên Mac | Trình duyệt trên Mac (qua Wi-Fi) |
| Bản build | `wokwi` | `robot` |
| Trang cấu hình | http://localhost:8180 | Địa chỉ hiện trên màn hình robot |

Cả hai đều dùng mic và loa của trình duyệt: Wokwi không giả lập Bluetooth, còn mạch thật không đủ RAM chạy cùng lúc Wi-Fi và Bluetooth. Micro, loa và camera vẫn có mặt trên mạch Wokwi dưới dạng custom chip, sáng lên theo trạng thái của robot.

## Chạy với Wokwi

**Cách nhanh:** bấm đúp `start.command` (hoặc chạy `./start.sh`). Script cài thư viện, build, bật server, mở trang web và VS Code. Cần có sẵn VS Code với hai tiện ích **PlatformIO IDE** và **Wokwi Simulator**.

- Lần đầu script hỏi API key OpenRouter (tạo ở openrouter.ai/keys) và lưu vào `server/.env` trên máy. Nên nhập ở đây, vì key nhập trong trang cấu hình sẽ mất khi khởi động lại giả lập.
- Script tự bật Wokwi trong VS Code. Lần đầu macOS hỏi quyền Accessibility cho Terminal, bấm cho phép rồi chạy lại. Đừng bấm phím hay chuột trong lúc script đang bật Wokwi.
- Đổi code hoặc API key xong thì chạy `./shutdown.sh` để tắt server cũ, rồi chạy lại `start.command`.

**Chạy từng bước:**

**1. Server**

```bash
cd server
python3 -m venv .venv                                  # chỉ lần đầu
.venv/bin/python -m pip install -r requirements.txt    # chỉ lần đầu
export OPENROUTER_API_KEY=...
.venv/bin/python main.py
```

Lần đầu Whisper sẽ tải model về máy.

**2. Robot**

1. Cài tiện ích **PlatformIO IDE** và **Wokwi Simulator** trong VS Code.
2. Mở riêng thư mục `firmware` bằng VS Code.
3. Build: `pio run -e wokwi`
4. Nhấn F1, chọn **Wokwi: Request a New License** (chỉ lần đầu).
5. Nhấn F1, chọn **Wokwi: Start Simulator**.

**3. Dùng thử**

1. Mở http://localhost:8000 và bấm **Bật mic và loa**.
2. Trên màn hình robot, chọn **Nói chuyện AI** hoặc **Bản đồ**. Chạm **Nói** rồi nói.
3. Trên trang web, bấm **Chạy camera giả lập** để xem cảnh báo. Chọn **Camera** trên màn hình robot để xem video ngay trên đó. Phía dưới trang có **Lịch sử**: lọc, tìm và **Xuất xlsx**.

Nếu robot không báo "Đã nối server AI", kiểm tra cửa sổ server có đang chạy không.

## Chạy trên mạch thật

1. Nối dây theo [docs/so-do-noi-day.md](docs/so-do-noi-day.md).
2. Nạp code: `cd firmware && pio run -e robot -t upload`
3. Chạy server cho cả mạng Wi-Fi: `.venv/bin/python main.py --lan`
4. Lấy địa chỉ IP của Mac: `ipconfig getifaddr en0`
5. Nối điện thoại vào Wi-Fi **Robot-Setup**, mật khẩu `00000000` (cũng hiện trên màn hình robot), rồi mở http://192.168.4.1
6. Chọn Wi-Fi nhà trong danh sách quét (hoặc gõ tay nếu Wi-Fi ẩn), nhập mật khẩu, địa chỉ server (ví dụ `192.168.1.10:8000`) và key nếu chưa đặt ở server.
7. Robot khởi động lại, nối server và đọc "<tên robot> đã kết nối tới loa" qua loa trình duyệt. Mở http://localhost:8000 trên Mac trước để nghe và nói.

## Telegram và lịch sử

Server ghi hội thoại, cảnh báo, lệnh và lúc robot nối/ngắt vào `server/data/history.db`. Trang web xem lại được và xuất Excel. Cảnh báo chỉ ghi khi loại cảnh báo đổi, không ghi mỗi lần cập nhật camera.

Bot Telegram chạy cùng server khi có token. Máy chạy server cần ra được internet.

1. Chat với [@BotFather](https://t.me/BotFather), gửi `/newbot`, lấy token.
2. Thêm vào `server/.env`:

```
TELEGRAM_BOT_TOKEN=token-cua-ban
TELEGRAM_CHAT_IDS=
```

3. Khởi động lại server, nhắn bot một câu. Bot trả về Chat ID của bạn. Điền ID đó vào `TELEGRAM_CHAT_IDS` (nhiều ID cách nhau bởi dấu phẩy), rồi khởi động lại server.
4. Chỉ các chat ID này mới điều khiển được robot.

| Lệnh | Việc |
|---|---|
| `/status` | ESP32, camera, trạng thái xe |
| `/camera` | Bật hoặc tắt camera giả lập |
| `/lichsu` | 10 sự kiện gần nhất |
| `/lichsu hoi` | Chỉ hội thoại |
| `/lichsu canhbao` | Chỉ cảnh báo |
| Gõ câu thường | Hỏi robot như ô chat trên web |

Khi camera giả lập báo gần xe trước, lệch làn hoặc quá tốc độ, bot gửi câu cảnh báo tới các chat ID đã cho phép.

Trên Windows, tạo môi trường rồi chạy server:

```powershell
cd server
python -m venv .venv
.\.venv\Scripts\python -m pip install -r requirements.txt
.\.venv\Scripts\python main.py
```

Mở http://localhost:8000. Script `start.sh` vẫn dành cho macOS.

Danh sách đầy đủ tính năng nằm ở [docs/tinh-nang.md](docs/tinh-nang.md).

## Camera hành trình

![Trang camera](docs/trang-camera.png)

Video là cảnh đường thật. **Tốc độ, khoảng cách và làn đường là số giả lập theo kịch bản**, không đo từ video. Câu trả lời của robot trong ảnh này là câu mẫu dùng khi kiểm thử.

Khoảng cách tối thiểu lấy theo Điều 11 [Thông tư 38/2024/TT-BGTVT](https://hoatieu.vn/phap-luat/thong-tu-38-2024-tt-bgtvt-227183), đường khô ráo:

| Tốc độ (km/h) | Tối thiểu (m) |
|---|---|
| 60 | 35 |
| trên 60 đến 80 | 55 |
| trên 80 đến 100 | 70 |
| trên 100 đến 120 | 100 |

Dưới 60 km/h thông tư không cho số cụ thể, code tạm dùng 35 m. Thông tư có thể đã được sửa đổi, hãy đối chiếu bản mới nhất trước khi trích dẫn.

## Giới hạn

- Đây là bản demo, không dùng để hỗ trợ lái xe thật.
- Bản đồ chỉ có một tuyến: Nhà thờ Đức Bà đến Landmark 81, không dùng GPS.
- Key đi từ robot tới server qua mạng nội bộ không mã hoá, và trang cấu hình không có đăng nhập. Chỉ dùng trong mạng Wi-Fi tin cậy.
- Khi chạy `--lan` mà key đặt ở server, ai trong mạng cũng có thể dùng ké key đó.
- Trang lịch sử và file Excel không có đăng nhập. Ai mở được trang web thì xem và xuất được lịch sử.
- Bot Telegram chỉ nhận lệnh từ chat ID đã ghi trong `TELEGRAM_CHAT_IDS`. Token bot nằm trong `server/.env`, không đưa lên git.
- Giọng Edge TTS là dịch vụ không chính thức, đôi khi không trả tiếng. Khi đó server chuyển sang giọng Linh có sẵn của macOS.

## Kiểm thử

```bash
cd server
.venv/bin/python -m pip install pytest httpx
.venv/bin/python -m pytest

Trên Windows: `.\.venv\Scripts\python -m pip install pytest httpx` rồi `.\.venv\Scripts\python -m pytest`.
```

## Nguồn và giấy phép

- Đôi mắt: [esp32-eyes](https://github.com/playfultechnology/esp32-eyes), GPLv3, đã chỉnh sửa (xem [CHANGES.md](firmware/lib/esp32-eyes/CHANGES.md)). Nếu phát hành firmware thì phải theo GPLv3.
- Bản đồ: © OpenStreetMap contributors, ODbL.
- Font: Be Vietnam Pro, OFL.
- Video: Mixkit, clip 42368, Mixkit Free License.
