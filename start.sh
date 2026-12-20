#!/bin/bash
# Chạy tất cả: cài thư viện, build robot, bật server, mở trang web và giả lập Wokwi.
set -e
cd "$(dirname "$0")"
URL=http://localhost:8000
ROBOT_URL=http://localhost:8180
READY=
PIO="$HOME/.platformio/penv/bin/pio"
[ -x "$PIO" ] || PIO=$(command -v pio) || { echo "Chưa có PlatformIO. Cài tiện ích PlatformIO IDE trong VS Code rồi chạy lại."; exit 1; }

# Key lưu ở server/.env, chỉ tài khoản này đọc được và không đưa lên git.
if [ -z "$OPENROUTER_API_KEY" ] && ! grep -qs '^OPENROUTER_API_KEY=.' server/.env && [ -t 0 ]; then
  read -t 60 -rsp "Dán API key OpenRouter (Enter để bỏ qua, tự bỏ qua sau 60 giây): " key || true; echo
  [ -z "$key" ] || (umask 077; echo "OPENROUTER_API_KEY=$key" >> server/.env)
fi
if [ -z "$OPENROUTER_API_KEY" ] && [ -f server/.env ]; then
  OPENROUTER_API_KEY=$(sed -n 's/^OPENROUTER_API_KEY=//p' server/.env)
  export OPENROUTER_API_KEY
fi

echo "1/4 Thư viện server"
[ -x server/.venv/bin/python ] || python3 -m venv server/.venv
server/.venv/bin/python -c "import anthropic, fastapi, faster_whisper, edge_tts, openpyxl" 2>/dev/null ||
  server/.venv/bin/python -m pip install -q -r server/requirements.txt

echo "2/4 Build robot (lần đầu mất vài phút)"
"$PIO" run -s -d firmware -e wokwi

echo "3/4 Bật server"
if curl -fs "$URL" | grep -q "Robot trên xe"; then
  echo "Server đang chạy sẵn, dùng luôn."
else
  (cd server && exec .venv/bin/python main.py) &
  SERVER=$!
  trap 'kill $SERVER 2>/dev/null' EXIT
  until curl -fs -o /dev/null "$URL"; do
    kill -0 $SERVER 2>/dev/null || { echo "Server không chạy được, xem lỗi ở trên."; exit 1; }
    sleep 1
  done
fi

echo "4/4 Bật Wokwi và mở trang web"
open -a "Visual Studio Code" firmware
echo "Đang bật Wokwi, đừng bấm phím hay chuột trong vài giây..."
# Chọn lệnh trong bảng lệnh F1. Dán thay vì gõ để bộ gõ tiếng Việt không làm sai chữ.
osascript <<'EOF' || echo "Không bấm được lệnh trong VS Code. Vào System Settings > Privacy & Security > Accessibility, bật quyền cho ứng dụng đang chạy script này (Terminal), rồi chạy lại."
on inFirmware()
  tell application "System Events" to tell process "Code"
    if not frontmost or (count of windows) is 0 then return false
    return name of window 1 ends with "firmware"
  end tell
end inFirmware

repeat 30 times
  if inFirmware() then exit repeat
  delay 1
end repeat
delay 4
if not inFirmware() then error "Cửa sổ firmware không ở phía trước."
set old to the clipboard as record
try
  set the clipboard to "Wokwi: Start Simulator"
  tell application "System Events"
    key code 122
    delay 1
    keystroke "v" using command down
    delay 1.5
  end tell
  if not inFirmware() then error "Cửa sổ VS Code bị đổi giữa chừng, hãy chạy lại."
  tell application "System Events" to key code 36
  delay 1
on error msg
  set the clipboard to old
  error msg
end try
set the clipboard to old
EOF

for _ in {1..90}; do
  curl -fs -m 3 -o /dev/null "$ROBOT_URL" && READY=1 && break
  sleep 1
done
open "$URL"
if [ -n "$READY" ]; then
  echo "Xong. Server: $URL, cấu hình robot: $ROBOT_URL"
else
  echo "LỖI: Wokwi chưa chạy nên $ROBOT_URL chưa mở được. Xem thông báo trong cửa sổ VS Code của thư mục firmware."
fi
[ -z "$SERVER" ] || { echo "Giữ cửa sổ này mở. Nhấn Ctrl+C để tắt server."; wait $SERVER; }
