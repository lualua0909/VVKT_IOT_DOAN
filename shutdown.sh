#!/bin/bash
# Tắt server robot đang chạy ở cổng 8000. Chạy lại start.sh để bật bản mới.
PORT=8000

pids=$(lsof -nP -tiTCP:$PORT -sTCP:LISTEN)
[ -n "$pids" ] || { echo "Không có server nào đang chạy."; exit 0; }
for p in $pids; do
  case "$(ps -o command= -p "$p")" in
    *[Pp]ython*main.py*) kill "$p" ;;
    *) echo "Cổng $PORT đang do chương trình khác dùng (PID $p), không tắt: $(ps -o command= -p "$p")"; exit 1 ;;
  esac
done

# Server đóng cổng trước rồi mới thoát, và có thể chờ mãi nếu trang web còn mở, nên tắt hẳn sau 5 giây.
for _ in {1..10}; do
  kill -0 $pids 2>/dev/null || { echo "Đã tắt server."; exit 0; }
  sleep 0.5
done
kill -9 $pids 2>/dev/null
sleep 0.5
! kill -0 $pids 2>/dev/null || { echo "Chưa tắt được server (PID $pids)."; exit 1; }
echo "Đã tắt server."
