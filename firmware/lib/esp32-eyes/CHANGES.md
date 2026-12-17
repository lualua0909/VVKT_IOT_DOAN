Nguồn: https://github.com/playfultechnology/esp32-eyes (commit 2738dbf, GPLv3, xem LICENSE).

Thay đổi so với bản gốc:
- Vẽ vào `LGFX_Sprite eyeCanvas` (LovyanGFX) thay cho OLED SSD1306 qua u8g2.
- Phóng to mắt theo `EYE_SCALE` trong `Eye::Draw()`.
- `Face` không còn khởi tạo màn hình; chương trình chính đẩy sprite ra màn hình.
- Khởi tạo `EyeConfig`, `Transformation` và `CurrentEmotion` (bản gốc để giá trị rác lúc mới bật).
- `Preset_Awe`: bỏ độ nghiêng cạnh dưới, vì khi phóng to nó để lại vệt thừa.
