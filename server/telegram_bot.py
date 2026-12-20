"""Bot Telegram điều khiển robot. Chỉ chat ID trong TELEGRAM_CHAT_IDS được dùng lệnh."""
import asyncio
import logging
import os

import httpx

import history

log = logging.getLogger("robot")

HELP = """Lệnh robot:
/status — trạng thái robot và xe
/camera — bật hoặc tắt camera giả lập
/lichsu — 10 sự kiện gần nhất
/lichsu hoi — chỉ hội thoại
/lichsu canhbao — chỉ cảnh báo
/lichsu lenh — chỉ lệnh điều khiển
/lichsu ketnoi — chỉ kết nối robot
/help — danh sách lệnh

Gõ câu thường để hỏi robot."""

KIND_ALIAS = {"hoi": "chat", "hỏi": "chat", "chat": "chat",
              "canhbao": "alert", "cảnh báo": "alert", "canh báo": "alert",
              "lenh": "command", "lệnh": "command",
              "ketnoi": "connection", "kết nối": "connection"}


def token() -> str:
    return os.getenv("TELEGRAM_BOT_TOKEN", "").strip()


def enabled() -> bool:
    return bool(token())


def allowed_ids() -> set[str]:
    raw = os.getenv("TELEGRAM_CHAT_IDS", "")
    return {part.strip() for part in raw.split(",") if part.strip()}


def _api_url(method: str) -> str:
    return f"https://api.telegram.org/bot{token()}/{method}"


async def api(method: str, payload: dict | None = None) -> dict:
    async with httpx.AsyncClient(timeout=40) as client:
        r = await client.post(_api_url(method), json=payload or {})
        data = r.json()  # không dùng raise_for_status: câu lỗi của nó chứa URL có token
    if not data.get("ok"):
        raise RuntimeError(data.get("description") or "Telegram lỗi")
    return data


async def send(chat_id, text: str):
    text = str(text).strip()[:3500] or "..."
    await api("sendMessage", {"chat_id": chat_id, "text": text})


async def notify(text: str):
    if not enabled():
        return
    ids = allowed_ids()
    if not ids:
        return
    for chat_id in ids:
        try:
            await send(chat_id, text)
        except Exception:
            log.exception("Không gửi được cảnh báo Telegram tới %s", chat_id)


_sending: set[asyncio.Task] = set()  # giữ tham chiếu để task không bị dọn giữa chừng


def notify_soon(text: str):
    """Gửi cảnh báo ở nền, để mạng chậm không làm đứng vòng camera."""
    task = asyncio.create_task(notify(text))
    _sending.add(task)
    task.add_done_callback(_sending.discard)


def format_history(items: list[dict]) -> str:
    if not items:
        return "Chưa có lịch sử."
    lines = []
    for e in reversed(items):
        kind = history.KIND_VI.get(e["kind"], e["kind"])
        source = history.SOURCE_VI.get(e["source"], e["source"])
        lines.append(f"{e['ts']} · {kind} · {source}\n{e['text']}")
    return "\n\n".join(lines)


def status_text(robot) -> str:
    device = "đã nối" if robot.device else "chưa nối"
    camera = "đang chạy" if robot.drive_task else "tắt"
    return (f"Robot: {robot.cfg.get('name') or 'Robo'}\n"
            f"ESP32: {device}\n"
            f"Camera: {camera}\n"
            f"Trạng thái: {robot.state}\n"
            f"{robot.car_status()}")


def _command(text: str) -> tuple[str, str]:
    if not text.startswith("/"):
        return "", text
    head, _, rest = text.partition(" ")
    name = head[1:].split("@", 1)[0].lower()
    return name, rest.strip()


async def handle_message(chat_id, text: str, robot, reply=send) -> str | None:
    """Xử lý một tin nhắn. reply dùng để test không cần mạng. Trả về câu đã gửi."""
    text = (text or "").strip()
    if not text:
        return None
    if str(chat_id) not in allowed_ids():
        msg = (f"Chat này chưa được phép điều khiển robot.\n"
               f"Chat ID của bạn: {chat_id}\n"
               f"Thêm ID này vào TELEGRAM_CHAT_IDS trong server/.env rồi khởi động lại server.")
        await reply(chat_id, msg)
        return msg

    name, arg = _command(text)
    if name in ("start", "help"):
        await reply(chat_id, HELP)
        return HELP
    if name == "status":
        msg = status_text(robot)
        await reply(chat_id, msg)
        return msg
    if name == "camera":
        await robot.toggle_drive("telegram")
        msg = "Đã bật camera giả lập." if robot.drive_task else "Đã tắt camera giả lập."
        await reply(chat_id, msg)
        return msg
    if name in ("lichsu", "history"):
        kind = KIND_ALIAS.get(arg.lower(), "") if arg else ""
        if arg and not kind:
            msg = "Dùng: /lichsu, /lichsu hoi, /lichsu canhbao, /lichsu lenh hoặc /lichsu ketnoi"
            await reply(chat_id, msg)
            return msg
        msg = format_history(history.recent(10, kind))
        await reply(chat_id, msg)
        return msg
    if name:
        msg = "Lệnh không có. Gõ /help để xem danh sách."
        await reply(chat_id, msg)
        return msg

    if robot.state != "idle":
        msg = "Robot đang bận, bạn thử lại sau."
        await reply(chat_id, msg)
        return msg
    replies = []
    got = asyncio.Event()

    def on_reply(answer: str):
        replies.append(answer)
        got.set()

    # Chạy qua robot.start để robot luôn về idle. Trả lời ngay khi có chữ, không chờ đọc xong.
    task = await robot.start(robot.answer(text[:1000], source="telegram", on_reply=on_reply))
    waiter = asyncio.create_task(got.wait())
    try:
        await asyncio.wait({task, waiter}, return_when=asyncio.FIRST_COMPLETED)
    finally:
        waiter.cancel()
    if replies:
        answer = replies[0]
    else:
        answer = "Câu hỏi đã bị huỷ." if task.cancelled() else task.result() or "Có lỗi khi hỏi robot."
    await reply(chat_id, answer)
    await asyncio.wait({task})  # đọc xong mới nhận tin kế, để câu hỏi gửi liền nhau không bị báo bận
    return answer


async def handle_update(update: dict, robot, reply=send):
    msg = update.get("message") or update.get("edited_message") or {}
    chat = msg.get("chat") or {}
    chat_id = chat.get("id")
    text = msg.get("text")
    if chat_id is None or not text:
        return
    await handle_message(chat_id, text, robot, reply=reply)


async def run(robot_ref):
    offset = 0
    log.info("Telegram bot bắt đầu nhận lệnh")
    while True:
        try:
            data = await api("getUpdates", {"timeout": 25, "offset": offset, "allowed_updates": ["message"]})
            for update in data.get("result") or []:
                offset = update["update_id"] + 1
                try:
                    await handle_update(update, robot_ref())
                except Exception:
                    log.exception("Lỗi khi xử lý tin Telegram")
        except asyncio.CancelledError:
            raise
        except Exception:
            log.exception("Telegram bot lỗi, thử lại sau 3 giây")
            await asyncio.sleep(3)
