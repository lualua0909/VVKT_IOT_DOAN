# Tính năng robot trợ lý trên ô tô

Danh sách tính năng hiện có của dự án `VVKT_IOT_DOAN`. Đây là bản demo, không dùng để hỗ trợ lái xe thật.

## 1. Robot ESP32

- Màn hình 320×240, đôi mắt biểu cảm theo thư viện esp32-eyes.
- Màn hình chính: **Nói chuyện AI**, **Bản đồ** và **Camera**.
- 18 cảm xúc, chọn tay trên màn hình hoặc do AI chọn khi trả lời.
- 6 cử chỉ: nháy mắt, nhìn trái, nhìn phải, gật đầu, lắc đầu, ngủ.
- Nút **Nói**: bắt đầu nghe, bấm lần nữa khi nói xong, bấm khi đang nghĩ hoặc đang nói để huỷ.
- Phụ đề câu trả lời trên màn hình mặt.
- Còi bíp trên mạch thật khi bắt đầu nghe, nghe xong, có câu trả lời, và khi cảnh báo nặng lên.
- Điều khiển bằng cảm ứng. Mạch thật còn dùng nút joystick: nhấn ngắn chuyển nút, nhấn giữ để chọn.
- Trên Wokwi, chip mic, loa và camera sáng theo trạng thái robot.

## 2. Dẫn đường giả lập

- Một tuyến: Nhà thờ Đức Bà đến Landmark 81. Không dùng GPS.
- Bản đồ hiện trên màn hình robot.
- Chạm bản đồ để tạm dừng hoặc chạy tiếp. Đến nơi thì chạm để đi lại từ đầu.
- Robot đọc câu chỉ đường: còn bao xa, rẽ, đã đến nơi.
- AI nhận tóm tắt vị trí hiện tại để trả lời kiểu “còn bao xa”.
- AI có thể tự mở bản đồ hoặc quay lại màn hình mặt khi người dùng yêu cầu.

## 3. Nói chuyện với AI

- Nhận giọng nói tiếng Việt bằng Whisper trên server.
- Hỏi AI qua OpenRouter, model miễn phí. Nếu model đang chọn không dùng được thì thử model kế tiếp.
- AI trả lời ngắn bằng tiếng Việt, kèm cảm xúc và cử chỉ.
- Nhớ 10 lượt hỏi đáp gần nhất trong lúc server còn chạy.
- Đọc câu trả lời bằng Edge TTS: Hoài My hoặc Nam Minh. Nếu Edge lỗi thì dùng giọng Linh trên macOS.
- Mic và loa mặc định lấy từ trình duyệt trên máy chạy server.
- Có thể gõ câu hỏi trên trang web hoặc Telegram thay cho nói.
- Khi robot và loa trình duyệt cùng nối, robot tự chào một câu.
- Câu nhắc dẫn đường hoặc cảnh báo không chen ngang lúc đang trò chuyện; nói sau khi robot rảnh.
- Trạng thái xe được gửi kèm mỗi câu hỏi. AI chỉ nhắc khi người dùng hỏi hoặc khi có nguy hiểm. AI không điều khiển xe.

## 4. Camera hành trình giả lập

- Trang web phát video đường thật và phủ làn đường, khoảng cách, xe phía trước.
- Tốc độ, khoảng cách và lệch làn là kịch bản giả lập, không nhận diện từ video.
- Cảnh báo theo thứ tự nặng nhất:
  - gần xe trước hơn khoảng cách tối thiểu
  - lệch làn
  - quá tốc độ 80 km/h
- Khoảng cách tối thiểu theo Điều 11 Thông tư 38/2024/TT-BGTVT, đường khô ráo. Dưới 60 km/h tạm dùng 35 m.
- Cảnh báo hiện trên trang web và màn hình robot, robot đọc câu cảnh báo.
- Nút trên web bật hoặc tắt camera giả lập.
- Màn **Camera** trên robot chiếu video này qua Wi-Fi, 320×180, kèm tốc độ và cảnh báo. Phần phủ làn đường chỉ có trên web.

## 5. Trang web điều khiển

Địa chỉ: http://localhost:8000

- Xem server, ESP32, âm thanh, model và Telegram đang bật hay tắt.
- Bật mic và loa, chỉ bật loa, hoặc bật lại mic.
- Nói hoặc gõ câu hỏi, xem hội thoại ngay trên trang.
- Chạy hoặc dừng camera giả lập, xem tốc độ, khoảng cách và cảnh báo hiện tại.
- Link mở trang cấu hình robot khi chạy Wokwi.

## 6. Lịch sử và xuất Excel

- Server ghi sự kiện vào `server/data/history.db`, còn sau khi tắt server.
- Ghi hội thoại, cảnh báo, lệnh điều khiển, lúc robot nối hoặc ngắt.
- Cảnh báo chỉ ghi khi loại cảnh báo đổi, không ghi mỗi lần camera cập nhật.
- Trang web xem lại lịch sử, lọc theo loại và nguồn, tìm theo chữ, phân trang.
- Sự kiện mới hiện ngay trên trang, không cần tải lại.
- Thống kê trong ngày: số câu hỏi, số cảnh báo, gần xe trước, lệch làn, quá tốc độ, số lệnh.
- Xuất file `lich-su-robot.xlsx` theo đúng bộ lọc đang xem.
- Cột Excel: thời gian, nguồn, loại, vai trò, nội dung, tốc độ, khoảng cách, cảnh báo.

## 7. Bot Telegram

Bật khi `server/.env` có `TELEGRAM_BOT_TOKEN`. Chỉ chat ID trong `TELEGRAM_CHAT_IDS` được điều khiển.

| Lệnh | Việc |
|---|---|
| `/start`, `/help` | Danh sách lệnh |
| `/status` | ESP32, camera, trạng thái xe, dẫn đường |
| `/camera` | Bật hoặc tắt camera giả lập |
| `/lichsu` | 10 sự kiện gần nhất |
| `/lichsu hoi` | Chỉ hội thoại |
| `/lichsu canhbao` | Chỉ cảnh báo |
| `/lichsu lenh` | Chỉ lệnh điều khiển |
| `/lichsu ketnoi` | Chỉ kết nối robot |
| Gõ câu thường | Hỏi robot như ô chat trên web |

- Chat chưa được phép sẽ nhận Chat ID để thêm vào cấu hình, và không điều khiển được robot.
- Khi camera báo gần xe trước, lệch làn hoặc quá tốc độ, bot gửi câu cảnh báo tới các chat ID đã cho phép.
- Hỏi từ Telegram cũng hiện trên màn hình robot và trang web nếu robot đang nối.

## 8. Cấu hình robot

Trang cấu hình chạy ngay trên ESP32. Wokwi: http://localhost:8180. Mạch thật: địa chỉ hiện trên màn hình, hoặc http://192.168.4.1 khi robot phát Wi-Fi `Robot-Setup`.

- Quét Wi-Fi 2,4 GHz, chọn mạng hoặc gõ tay nếu Wi-Fi ẩn.
- Nhập mật khẩu, hoặc đánh dấu Wi-Fi không mật khẩu.
- Địa chỉ server AI. Để trống thì robot tự tìm server trong mạng khi server chạy `--lan`.
- Chọn model, nhập hoặc xoá OpenRouter API key. Đổi địa chỉ server mà không nhập lại key thì key cũ bị xoá.
- Đặt tên robot, giọng đọc, chiều cảm ứng.
- Cấu hình lưu trong flash ESP32, còn sau khi tắt nguồn trên mạch thật. Trên Wokwi, key nhập ở trang cấu hình mất khi khởi động lại giả lập.
- Nếu địa chỉ server để trống, robot tự tìm server qua mDNS khi chạy `--lan`.

## 9. Bluetooth

- Code có sẵn mic và loa Bluetooth HFP cho ESP32 đời đầu.
- Bản đang dùng đặt `USE_BT=0` vì ESP32 không đủ RAM chạy cùng lúc Wi-Fi và Bluetooth. Wokwi cũng không giả lập Bluetooth.
- Khi tắt Bluetooth, trang cấu hình báo bản này không dùng Bluetooth. Mic và loa dùng trình duyệt.

## 10. Chạy và kiểm thử

- Wokwi hoặc mạch ESP32 thật.
- macOS: `start.command` hoặc `start.sh` cài thư viện, build, bật server, mở trang web. `shutdown.sh` tắt server.
- Windows: chạy server bằng Python trong `server/.venv`.
- Server chỉ máy này dùng được, hoặc `--lan` để ESP32 trong cùng Wi-Fi nối vào.
- Kiểm thử tự động bằng pytest, không gọi AI và không cần mạng.

## Giới hạn

- Bản đồ chỉ một tuyến, không GPS.
- Số liệu camera là giả lập.
- Trang cấu hình, trang lịch sử và file Excel không có đăng nhập.
- Key đi trong mạng nội bộ không mã hoá.
- Bot Telegram cần internet trên máy chạy server.
- Giọng Edge TTS đôi khi không trả tiếng.
