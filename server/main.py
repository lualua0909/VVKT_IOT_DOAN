"""Server AI của robot.

    python main.py          chỉ máy này dùng được (chạy với Wokwi)
    python main.py --lan    mạch ESP32 thật trong cùng Wi-Fi nối được
"""
import asyncio
import json
import logging
import os
import pathlib
import socket
import sys
import time
import unicodedata
from contextlib import asynccontextmanager
from urllib.parse import urlparse

import uvicorn
from fastapi import FastAPI, Query, WebSocket, WebSocketDisconnect
from fastapi.responses import Response
from fastapi.staticfiles import StaticFiles

import adas
import brain
import camera
import history
import telegram_bot

log = logging.getLogger("robot")
# Key mặc định nằm trong server/.env (git bỏ qua); biến môi trường đặt sẵn thì được ưu tiên.
_env = pathlib.Path(__file__).with_name(".env")
for line in _env.read_text().splitlines() if _env.exists() else []:
    k, sep, v = line.partition("=")
    if sep and not k.strip().startswith("#"):
        os.environ.setdefault(k.strip(), v.strip())
PORT = int(os.getenv("PORT", "8000"))
MAX_LISTEN = 30  # giây
MAX_AUDIO = 5_000_000  # byte


class Robot:
    """Trạng thái của một robot: idle -> listening -> thinking -> speaking -> idle."""

    def __init__(self):
        self.device: WebSocket | None = None
        self.web: set[WebSocket] = set()
        self.speaker: WebSocket | None = None  # trang web đang làm mic + loa
        self.cfg = {"apiKey": "", "model": brain.MODELS[0], "name": "Robo", "voice": brain.VOICES[0], "rate": 0}
        self.state = "idle"
        self.task: asyncio.Task | None = None
        self.history: list = []
        self.nav = "chưa bật dẫn đường"
        self.pcm = bytearray()
        self.blob: asyncio.Future | None = None
        self.played = asyncio.Event()
        self.stop_listening = asyncio.Event()
        self.next_notice = ""  # câu báo đến lúc robot đang bận
        self.drive: dict | None = None
        self.drive_task: asyncio.Task | None = None
        self.drive_began = 0.0
        self.tts_cache: dict = {}
        self.greeted = False  # đã chào qua loa máy tính cho lần nối này

    # ---------- gửi ----------
    async def send(self, ws: WebSocket | None, msg: dict | bytes):
        if ws is None:
            return
        try:
            await (ws.send_bytes(msg) if isinstance(msg, bytes) else ws.send_text(json.dumps(msg, ensure_ascii=False)))
        except (WebSocketDisconnect, RuntimeError):
            pass  # vòng nhận của kết nối đó sẽ tự dọn

    async def send_web(self, msg: dict):
        await asyncio.gather(*(self.send(w, msg) for w in list(self.web)))

    async def set_state(self, state: str, caption: str | None = None):
        self.state = state
        msg = {"type": "voice", "state": state} | ({"caption": caption} if caption else {})
        await asyncio.gather(self.send(self.device, msg), self.send_web(msg))

    async def send_status(self):
        await self.send_web({"type": "status", "device": self.device is not None, "bluetooth": self.cfg["rate"] > 0,
                             "model": self.cfg["model"], "name": self.cfg["name"], "driving": self.drive_task is not None,
                             "telegram": telegram_bot.enabled()})

    async def record(self, kind: str, text: str, *, source: str, role: str = "",
                     speed=None, distance=None, alert: str = ""):
        try:
            event = history.add(source, kind, text, role=role, speed=speed, distance=distance, alert=alert)
        except Exception:
            log.exception("Không ghi được lịch sử")
            return
        await self.send_web({"type": "history", "event": event})

    # ---------- hội thoại ----------
    async def start(self, coro) -> asyncio.Task:
        """Chạy một việc, huỷ việc đang dở. Task trả về câu báo lỗi, hoặc None nếu êm."""
        await self.cancel()
        self.task = asyncio.create_task(self.run(coro))
        return self.task

    async def cancel(self):
        task, self.task = self.task, None
        if task and not task.done():
            task.cancel()
            await asyncio.gather(task, return_exceptions=True)

    async def run(self, coro) -> str | None:
        caption = None
        try:
            await coro
        except brain.BrainError as e:
            caption = str(e)
            await self.record("chat", caption, source="system", role="bot")
        except asyncio.CancelledError:
            raise
        except Exception:
            log.exception("Lỗi khi xử lý hội thoại")
            caption = "Có lỗi, xem cửa sổ server để biết chi tiết."
            await self.record("chat", caption, source="system", role="bot")
        await self.set_state("idle", caption)
        if self.next_notice:
            text, self.next_notice = self.next_notice, ""
            try:
                await self.say(text)
            except brain.BrainError:
                pass
            await self.set_state("idle")
        return caption

    async def mic(self):
        if self.state == "listening":
            self.stop_listening.set()
        elif self.state == "idle":
            await self.start(self.listen())
        else:  # đang nghĩ hoặc đang nói: ngắt lời
            await self.cancel()
            await self.set_state("idle", "Chạm vào micro rồi nói")

    async def listen(self):
        bluetooth = self.cfg["rate"] > 0
        if not bluetooth and self.speaker is None:
            raise brain.BrainError(f"Mở http://localhost:{PORT} và bật mic, loa trước nhé.")
        self.stop_listening.clear()
        self.pcm.clear()
        self.blob = asyncio.get_running_loop().create_future()
        await self.set_state("listening", "Đang nghe... chạm lần nữa khi nói xong")
        try:
            await asyncio.wait_for(self.stop_listening.wait(), MAX_LISTEN)
        except TimeoutError:
            pass
        await self.set_state("thinking", "Để mình nghĩ chút...")
        if bluetooth:
            audio = brain.pcm_to_wav(bytes(self.pcm), self.cfg["rate"] or 16000)
        else:
            try:
                audio = await asyncio.wait_for(self.blob, 5)
            except TimeoutError:
                raise brain.BrainError("Không nhận được âm thanh từ trình duyệt.") from None
        try:
            text = await asyncio.to_thread(brain.transcribe, audio)
        except Exception as e:  # file ghi âm rỗng hoặc hỏng
            log.warning("Whisper: %r", e)
            text = ""
        if not text:
            raise brain.BrainError("Mình chưa nghe rõ, bạn nói lại nhé.")
        await self.answer(text, source="voice")

    async def answer(self, text: str, show: bool = True, source: str = "web", on_reply=None):
        if show:
            await self.send_web({"type": "heard", "text": text})
        if source == "system":
            await self.record("connection", "Robot chào khi đã nối loa", source="system")
        else:
            await self.record("chat", text, source=source, role="user")
        await self.set_state("thinking", "Để mình nghĩ chút...")
        c = self.cfg
        r = await brain.ask(self.history, text, self.car_status(), key=c["apiKey"], model=c["model"], name=c["name"])
        # Font trên màn hình chỉ có chữ dựng sẵn (NFC).
        reply = unicodedata.normalize("NFC", r["reply"])
        msg = {"type": "reply", "text": reply, "emotion": r["emotion"], "action": r["action"]}
        await asyncio.gather(self.send(self.device, msg), self.send_web(msg))
        await self.record("chat", reply, source=source, role="bot")
        if on_reply:
            on_reply(reply)
        await self.say(reply)

    def car_status(self) -> str:
        d = self.drive
        camera = "camera tắt" if d is None else (
            f"tốc độ {d['speed']} km/h, giới hạn {d['limit']} km/h, cách xe trước {d['distance']} m "
            f"(tối thiểu {d['min_gap']} m), cảnh báo: {d['alert'] or 'không có'}")
        return f"{camera}; dẫn đường: {self.nav}"

    async def say(self, text: str):
        key = (text, self.cfg["voice"])
        if key not in self.tts_cache:
            if len(self.tts_cache) > 50:
                self.tts_cache.clear()
            self.tts_cache[key] = await brain.speak(*key)
        audio = self.tts_cache[key]
        await self.set_state("speaking")
        rate = self.cfg["rate"]
        if rate and self.device:
            pcm = await asyncio.to_thread(brain.audio_to_pcm, audio, rate)
            # ESP32 chỉ đệm được 12 KB nên gửi sát thời gian thực, đi trước 250 ms.
            step, begin = rate * 2 // 20, time.monotonic()
            for i in range(0, len(pcm), step):
                await self.send(self.device, pcm[i: i + step])
                await asyncio.sleep(max(0, begin + (i + step) / (rate * 2) - 0.25 - time.monotonic()))
            await asyncio.sleep(0.4)
        elif self.speaker:
            self.played.clear()
            await self.send(self.speaker, audio)
            try:
                await asyncio.wait_for(self.played.wait(), len(audio) / 6000 + 4)  # MP3 48 kbit/s
            except TimeoutError:
                pass

    async def notice(self, text: str):
        """Câu tự phát (dẫn đường, cảnh báo): không chen ngang khi đang trò chuyện."""
        if self.state == "idle":
            await self.start(self.say(text))
        else:
            self.next_notice = text

    async def greet(self):
        """Chào một lần khi đã có cả ESP32 lẫn loa trình duyệt; câu chào do model tạo để biết model chạy được."""
        if self.device and self.speaker and not self.greeted and self.state == "idle":
            self.greeted = True
            now = time.strftime("%H:%M")
            await self.start(self.answer(f"[Hệ thống: robot vừa kết nối lúc {now}] Hãy tự nghĩ một câu chào ngắn, mới, khác các lần trước "
                                         "(có thể hợp với giờ trong ngày) và cho biết bạn đã sẵn sàng.", show=False, source="system"))

    # ---------- camera giả lập ----------
    async def toggle_drive(self, source: str = "web"):
        if self.drive_task:
            self.drive_task.cancel()
            self.drive_task = self.drive = None
            safe = {"type": "adas", "speed": 0, "level": 0, "alert": ""}
            await asyncio.gather(self.send(self.device, safe), self.send_web({"type": "adas_off"}))
            await self.record("command", "Tắt camera giả lập", source=source)
        else:
            self.drive_began = time.monotonic()
            self.drive_task = asyncio.create_task(self.drive_loop())
            await self.record("command", "Bật camera giả lập", source=source)
        await self.send_status()

    async def drive_loop(self):
        last = ""
        while True:
            t = time.monotonic() - self.drive_began
            self.drive = d = adas.assess(adas.sample(t))
            await asyncio.gather(
                self.send(self.device, {"type": "adas", "speed": d["speed"], "level": d["level"], "alert": d["alert"]}),
                self.send_web({"type": "adas", **d}))
            if d["kind"] != last:
                last = d["kind"]
                if last:
                    await self.record("alert", d["alert"] or d["speech"], source="camera",
                                      speed=d["speed"], distance=d["distance"], alert=d["kind"])
                    await self.notice(d["speech"])
                    telegram_bot.notify_soon(d["speech"])
                else:
                    await self.record("alert", "Hết cảnh báo", source="camera",
                                      speed=d["speed"], distance=d["distance"])
            await asyncio.sleep(0.2)

    async def send_frame(self):
        """Robot vẽ xong khung này mới xin khung kế, nên mạng hay màn hình chậm chỉ giảm số hình mỗi giây, không dồn trễ."""
        if not self.drive_task or self.cfg["rate"]:  # có loa Bluetooth thì tin nhị phân là tiếng nói
            return await self.send(self.device, {"type": "cam_off"})
        for strip in await asyncio.to_thread(camera.frame_at, time.monotonic() - self.drive_began):
            await self.send(self.device, strip)


robot = Robot()


@asynccontextmanager
async def lifespan(_):
    history.init()
    asyncio.get_running_loop().run_in_executor(None, brain.load_whisper)  # nạp sẵn để câu đầu không phải chờ
    asyncio.get_running_loop().run_in_executor(None, camera.frames)
    bot_task = asyncio.create_task(telegram_bot.run(lambda: robot)) if telegram_bot.enabled() else None
    if bot_task:
        log.info("Telegram bot đang chạy")
    zc = info = None
    try:
        if "--lan" in sys.argv:
            from zeroconf import ServiceInfo
            from zeroconf.asyncio import AsyncZeroconf
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
                s.connect(("8.8.8.8", 80))  # không gửi gì, chỉ để hệ điều hành chọn IP mạng LAN
                ip = s.getsockname()[0]
            info = ServiceInfo("_robotai._tcp.local.", "robot-ai._robotai._tcp.local.", port=PORT, addresses=[socket.inet_aton(ip)], server="robot-ai.local.")
            zc = AsyncZeroconf()
            await zc.async_register_service(info)
            log.info("Quảng bá server trong mạng LAN: %s:%d", ip, PORT)
        yield
    finally:
        if bot_task:
            bot_task.cancel()
            await asyncio.gather(bot_task, return_exceptions=True)
        if zc:
            await zc.async_unregister_service(info)
            await zc.async_close()


app = FastAPI(lifespan=lifespan)


@app.websocket("/ws/device")
async def device_socket(ws: WebSocket):
    if ws.headers.get("origin") not in (None, "file://"):  # ESP32 gửi "file://", trang web lạ gửi địa chỉ của nó
        await ws.close(1008)
        return
    await ws.accept()
    robot.device = ws
    log.info("Robot đã kết nối")
    await robot.record("connection", "Robot đã kết nối", source="robot")
    try:
        while True:
            m = await ws.receive()
            if m["type"] == "websocket.disconnect":
                break
            if m.get("bytes"):
                if robot.state == "listening" and len(robot.pcm) < MAX_AUDIO:
                    robot.pcm += m["bytes"]
                continue
            d = json.loads(m["text"])
            kind = d.get("type")
            if kind == "hello":
                robot.cfg = {k: d.get(k) or default for k, default in
                             {"apiKey": "", "model": brain.MODELS[0], "name": "Robo", "voice": brain.VOICES[0], "rate": 0}.items()}
                await robot.send_status()
                await robot.send(ws, {"type": "voice", "state": robot.state})
                await robot.greet()
            elif kind == "mic":
                await robot.mic()
            elif kind == "cam":
                await robot.send_frame()
            elif kind == "nav":
                robot.nav = str(d.get("text", ""))[:300]
            elif kind == "say":
                await robot.notice(str(d.get("text", ""))[:300])
    except (WebSocketDisconnect, json.JSONDecodeError) as e:
        log.info("Robot ngắt: %r", e)
    finally:
        if robot.device is ws:
            robot.device = None
            robot.greeted = False
            robot.cfg["rate"] = 0
            await robot.record("connection", "Robot ngắt kết nối", source="robot")
            await robot.send_status()


@app.websocket("/ws/web")
async def web_socket(ws: WebSocket):
    if urlparse(ws.headers.get("origin", "")).netloc != ws.headers.get("host"):
        await ws.close(1008)  # chặn trang web lạ điều khiển robot
        return
    await ws.accept()
    robot.web.add(ws)
    await robot.send_status()
    await robot.send(ws, {"type": "voice", "state": robot.state})
    try:
        while True:
            m = await ws.receive()
            if m["type"] == "websocket.disconnect":
                break
            if m.get("bytes"):
                if robot.blob and not robot.blob.done() and len(m["bytes"]) < MAX_AUDIO:
                    robot.blob.set_result(m["bytes"])
                continue
            d = json.loads(m["text"])
            kind = d.get("type")
            if kind == "audio_ready":
                robot.speaker = ws
                await robot.greet()
            elif kind == "mic":
                await robot.mic()
            elif kind == "text" and str(d.get("text", "")).strip():
                await robot.start(robot.answer(str(d["text"]).strip()[:1000], source="web"))
            elif kind == "played":
                robot.played.set()
            elif kind == "drive":
                await robot.toggle_drive("web")
    except (WebSocketDisconnect, json.JSONDecodeError):
        pass
    finally:
        robot.web.discard(ws)
        if robot.speaker is ws:
            robot.speaker = None
            robot.greeted = False
            robot.played.set()


@app.get("/api/history")
def api_history(kind: str = "", source: str = "", q: str = "",
                limit: int = Query(50, ge=1, le=200), offset: int = Query(0, ge=0)):
    items, total = history.query(kind=kind, source=source, q=q, limit=limit, offset=offset)
    return {"items": items, "total": total}


@app.get("/api/stats")
def api_stats():
    return history.stats_today()


@app.get("/api/history.xlsx")
def api_history_xlsx(kind: str = "", source: str = "", q: str = ""):
    data = history.to_xlsx(kind=kind, source=source, q=q)
    return Response(data, media_type="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet",
                    headers={"Content-Disposition": 'attachment; filename="lich-su-robot.xlsx"'})


app.mount("/", StaticFiles(directory=pathlib.Path(__file__).parent / "web", html=True))

if __name__ == "__main__":
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(name)s %(message)s")
    logging.getLogger("faster_whisper").setLevel(logging.WARNING)
    logging.getLogger("httpx").setLevel(logging.WARNING)
    logging.getLogger("httpcore").setLevel(logging.WARNING)
    uvicorn.run(app, host="0.0.0.0" if "--lan" in sys.argv else "127.0.0.1", port=PORT, log_level="warning")
