"""Chạy: cd server && .venv/bin/python -m pytest -q     (không gọi AI, không cần mạng)"""
import asyncio
import io
import json
import math
import struct
import time
from types import SimpleNamespace

import pytest
from fastapi.testclient import TestClient

import adas
import brain
import camera
import history
import main
import telegram_bot


@pytest.mark.parametrize("speed,gap", [(50, 35), (60, 35), (61, 55), (80, 55), (81, 70), (100, 70), (101, 100), (130, 100)])
def test_min_gap(speed, gap):
    assert adas.min_gap(speed) == gap


def test_script_covers_every_alert_and_loops():
    kinds = {adas.assess(adas.sample(t / 10))["kind"] for t in range(0, int(adas.LOOP * 10) + 50)}
    assert kinds == {"", "gap", "lane", "speed"}


def test_gap_beats_speeding():
    assert adas.assess(adas.Sample(100, 20, 0))["kind"] == "gap"


def test_pcm_wav_survives_odd_bytes():
    assert brain.pcm_to_wav(b"\0" * 101, 8000)[:4] == b"RIFF"


@pytest.fixture
def client(monkeypatch, tmp_path):
    main.robot = main.Robot()
    history.set_db(tmp_path / "history.db")
    monkeypatch.delenv("TELEGRAM_BOT_TOKEN", raising=False)
    monkeypatch.setattr(brain, "load_whisper", lambda: None)
    monkeypatch.setattr(brain, "transcribe", lambda audio: "mở bản đồ" if audio else "")
    monkeypatch.setattr(brain, "audio_to_pcm", lambda audio, rate: b"\1\0" * 800)

    async def ask(history, text, car, **kw):
        assert kw["key"] == "k1" and "Landmark" in car
        return {"reply": "Đây nhé", "emotion": "Happy", "action": "open_map"}

    async def speak(text, voice):
        return b"mp3"

    monkeypatch.setattr(brain, "ask", ask)
    monkeypatch.setattr(brain, "speak", speak)
    with TestClient(main.app) as c:
        yield c


def until(ws, want, **match):
    for _ in range(60):
        m = ws.receive()
        if want == "bytes":
            if m.get("bytes"):
                return m["bytes"]
        elif m.get("text"):
            d = json.loads(m["text"])
            if d["type"] == want and all(d.get(k) == v for k, v in match.items()):
                return d
    raise AssertionError(want)


HELLO = {"type": "hello", "apiKey": "k1", "model": brain.MODELS[0], "name": "Robo", "voice": ""}
ORIGIN = {"origin": "http://testserver"}


def test_talk_through_browser(client):
    with client.websocket_connect("/ws/device") as dev, client.websocket_connect("/ws/web", headers=ORIGIN) as web:
        dev.send_json(HELLO | {"rate": 0})
        dev.send_json({"type": "nav", "text": "đến Landmark 81"})
        web.send_json({"type": "audio_ready"})
        until(dev, "reply")
        web.send_json({"type": "played"})
        until(dev, "voice", state="idle")
        time.sleep(0.1)
        dev.send_json({"type": "mic"})
        until(web, "voice", state="listening")
        dev.send_json({"type": "mic"})
        until(web, "voice", state="thinking")
        web.send_bytes(b"webm")
        assert until(web, "heard")["text"] == "mở bản đồ"
        assert until(dev, "reply")["action"] == "open_map"
        assert until(web, "bytes") == b"mp3"
        web.send_json({"type": "played"})
        until(dev, "voice", state="idle")


def test_talk_through_bluetooth(client):
    with client.websocket_connect("/ws/device") as dev:
        dev.send_json(HELLO | {"rate": 16000})
        dev.send_json({"type": "nav", "text": "đến Landmark 81"})
        dev.send_json({"type": "mic"})
        until(dev, "voice", state="listening")
        dev.send_bytes(b"\0\0" * 1600)
        dev.send_json({"type": "mic"})
        until(dev, "reply", emotion="Happy")
        assert until(dev, "bytes") == b"\1\0" * 800
        until(dev, "voice", state="idle")


def test_mic_without_any_audio_explains(client):
    with client.websocket_connect("/ws/device") as dev:
        dev.send_json(HELLO | {"rate": 0})
        dev.send_json({"type": "mic"})
        assert "bật mic" in until(dev, "voice", state="idle", caption="Mở http://localhost:8000 và bật mic, loa trước nhé.")["caption"]


def test_drive_alerts_reach_robot(client):
    with client.websocket_connect("/ws/device") as dev, client.websocket_connect("/ws/web", headers=ORIGIN) as web:
        web.send_json({"type": "drive"})
        assert until(dev, "adas")["speed"] == 58
        web.send_json({"type": "drive"})
        until(web, "adas_off")


def test_camera_frames_reach_robot_only_while_driving(client):
    with client.websocket_connect("/ws/device") as dev, client.websocket_connect("/ws/web", headers=ORIGIN) as web:
        dev.send_json({"type": "cam"})
        until(dev, "cam_off")
        web.send_json({"type": "drive"})
        until(dev, "adas")
        dev.send_json({"type": "cam"})
        strips = [until(dev, "bytes") for _ in range(camera.PARTS)]
        assert all(s[:2] == b"\xff\xd8" and s[-2:] == b"\xff\xd9" for s in strips)
        web.send_json({"type": "drive"})
        until(web, "adas_off")


def test_camera_frames_fit_the_esp32():
    assert len(camera.frames()) == 123  # video 12,3 giây
    assert all(len(f) == camera.PARTS for f in camera.frames())
    assert max(len(s) for f in camera.frames() for s in f) < 15 * 1024  # giới hạn một tin của thư viện WebSockets
    assert camera.frame_at(1000) in camera.frames()


@pytest.mark.parametrize("path", ["/ws/web", "/ws/device"])
def test_foreign_site_is_rejected(client, path):
    with pytest.raises(Exception):
        with client.websocket_connect(path, headers={"origin": "https://evil.example"}) as ws:
            ws.receive_json()


def test_empty_credit_is_explained(monkeypatch):
    response = SimpleNamespace(status_code=402, headers={}, request=None)
    sent = {}

    class Client:
        def __init__(self, **kw):
            sent.update(kw)
            self.messages = self

        async def create(self, **kw):
            sent.update(kw)
            raise brain.anthropic.APIStatusError("Insufficient credits", response=response, body=None)

    monkeypatch.setattr(brain.anthropic, "AsyncAnthropic", Client)
    monkeypatch.setenv("OPENROUTER_API_KEY", "env-key")
    with pytest.raises(brain.BrainError, match="hết tiền"):
        asyncio.run(brain.ask([], "chào", "", key="", model="claude-haiku-5-5", name="Robo"))
    assert (sent["api_key"], sent["model"]) == ("env-key", brain.MODELS[0])  # model cũ lưu trong robot


def test_missing_key_is_explained(monkeypatch):
    monkeypatch.delenv("OPENROUTER_API_KEY", raising=False)
    with pytest.raises(brain.BrainError, match="Chưa có API key"):
        asyncio.run(brain.ask([], "chào", "", key="", model=brain.MODELS[0], name="Robo"))


def test_broken_json_is_not_remembered(monkeypatch):
    class Client:
        def __init__(self, **_):
            self.messages = self

        async def create(self, **_):
            return SimpleNamespace(stop_reason="end_turn", model="x", content=[SimpleNamespace(type="text", text="xin chào")])

    monkeypatch.setattr(brain.anthropic, "AsyncAnthropic", Client)
    history = []
    with pytest.raises(brain.BrainError, match="hỏi lại"):
        asyncio.run(brain.ask(history, "chào", "", key="k", model=brain.MODELS[0], name="Robo"))
    assert history == []


def test_history_filter_and_xlsx(tmp_path):
    history.set_db(tmp_path / "history.db")
    history.init()
    history.add("web", "chat", "mở bản đồ", role="user")
    history.add("camera", "alert", "GẦN QUÁ! 30 m / 35 m", speed=63, distance=30, alert="gap")
    items, total = history.query(kind="alert")
    assert total == 1 and items[0]["distance"] == 30
    found, n = history.query(q="bản đồ")
    assert n == 1 and found[0]["text"] == "mở bản đồ"
    book = history.to_xlsx(kind="chat")
    assert book[:2] == b"PK"


def test_history_api_and_export(client):
    with client.websocket_connect("/ws/device") as dev, client.websocket_connect("/ws/web", headers=ORIGIN) as web:
        dev.send_json(HELLO | {"rate": 0})
        dev.send_json({"type": "nav", "text": "đến Landmark 81"})
        time.sleep(0.1)
        web.send_json({"type": "text", "text": "xin chào"})
        until(web, "reply")
        until(web, "voice", state="idle")
    data = client.get("/api/history", params={"kind": "chat", "source": "web"}).json()
    texts = [e["text"] for e in data["items"]]
    assert "xin chào" in texts and "Đây nhé" in texts
    stats = client.get("/api/stats").json()
    assert stats["questions"] >= 1
    xlsx = client.get("/api/history.xlsx", params={"kind": "chat"})
    assert xlsx.status_code == 200
    assert xlsx.content[:2] == b"PK"
    assert "lich-su-robot.xlsx" in xlsx.headers["content-disposition"]


def test_telegram_rejects_unknown_chat(monkeypatch, tmp_path):
    history.set_db(tmp_path / "history.db")
    history.init()
    monkeypatch.setenv("TELEGRAM_CHAT_IDS", "111")
    sent = []

    async def reply(chat_id, text):
        sent.append((chat_id, text))

    robot = SimpleNamespace(state="idle")
    asyncio.run(telegram_bot.handle_message(222, "/status", robot, reply=reply))
    assert sent and "222" in sent[0][1] and "TELEGRAM_CHAT_IDS" in sent[0][1]


def test_telegram_status_history_and_camera(monkeypatch, tmp_path):
    history.set_db(tmp_path / "history.db")
    history.init()
    history.add("web", "chat", "còn bao xa", role="user")
    monkeypatch.setenv("TELEGRAM_CHAT_IDS", "111")
    sent = []

    async def reply(chat_id, text):
        sent.append(text)

    class Fake:
        device = object()
        drive_task = None
        state = "idle"
        cfg = {"name": "Robo"}

        def car_status(self):
            return "camera tắt; dẫn đường: đến Landmark 81"

        async def toggle_drive(self, source="web"):
            self.source = source
            self.drive_task = object()

    robot = Fake()
    asyncio.run(telegram_bot.handle_message(111, "/status", robot, reply=reply))
    asyncio.run(telegram_bot.handle_message(111, "/lichsu hoi", robot, reply=reply))
    asyncio.run(telegram_bot.handle_message(111, "/camera", robot, reply=reply))
    assert "ESP32: đã nối" in sent[0]
    assert "còn bao xa" in sent[1]
    assert sent[2] == "Đã bật camera giả lập." and robot.source == "telegram"


@pytest.fixture
def tele_robot(monkeypatch, tmp_path):
    """Robot thật, chỉ thay AI và giọng đọc."""
    history.set_db(tmp_path / "history.db")
    history.init()
    monkeypatch.setenv("TELEGRAM_CHAT_IDS", "111")

    async def ask(history, text, car, **kw):
        if text == "lỗi":
            raise brain.BrainError("Chưa có API key")
        return {"reply": f"trả lời {text}", "emotion": "Happy", "action": "none"}

    async def speak(text, voice):
        return b"mp3"

    monkeypatch.setattr(brain, "ask", ask)
    monkeypatch.setattr(brain, "speak", speak)
    return main.Robot()


def test_telegram_questions_leave_robot_idle(tele_robot):
    sent = []

    async def reply(chat_id, text):
        sent.append(text)

    async def go():
        for q in ("một", "lỗi", "hai"):
            await telegram_bot.handle_message(111, q, tele_robot, reply=reply)
            assert tele_robot.state == "idle"

    asyncio.run(go())
    assert sent == ["trả lời một", "Chưa có API key", "trả lời hai"]


@pytest.mark.parametrize("stuck_in,expected", [("ask", "Câu hỏi đã bị huỷ."), ("speak", "trả lời một")])
def test_telegram_survives_cancel(tele_robot, monkeypatch, stuck_in, expected):
    sent = []

    async def reply(chat_id, text):
        sent.append(text)

    async def forever(*_, **__):
        await asyncio.Event().wait()

    monkeypatch.setattr(brain, stuck_in, forever)

    async def go():
        q = asyncio.create_task(telegram_bot.handle_message(111, "một", tele_robot, reply=reply))
        await asyncio.sleep(0.1)
        await tele_robot.mic()  # bấm nút Nói để ngắt
        await asyncio.wait_for(q, 2)
        assert tele_robot.state == "idle"

    asyncio.run(go())
    assert sent == [expected]


def test_slow_telegram_does_not_freeze_camera(tele_robot, monkeypatch):
    frames = []

    async def slow(text):
        await asyncio.Event().wait()

    async def send_web(msg):
        if msg["type"] == "adas":
            frames.append(msg)

    monkeypatch.setattr(telegram_bot, "notify", slow)
    monkeypatch.setattr(adas, "sample", lambda t: adas.Sample(100, 20, 0))
    tele_robot.send_web = send_web

    async def go():
        task = asyncio.create_task(tele_robot.drive_loop())
        await asyncio.sleep(0.9)
        task.cancel()

    asyncio.run(go())
    assert len(frames) >= 3


def test_telegram_error_hides_token(monkeypatch):
    monkeypatch.setenv("TELEGRAM_BOT_TOKEN", "123:SECRET")
    real = telegram_bot.httpx.AsyncClient
    answer = telegram_bot.httpx.Response(401, json={"ok": False, "description": "Unauthorized"})
    transport = telegram_bot.httpx.MockTransport(lambda request: answer)
    monkeypatch.setattr(telegram_bot.httpx, "AsyncClient", lambda **kw: real(transport=transport, **kw))
    with pytest.raises(RuntimeError, match="Unauthorized") as e:
        asyncio.run(telegram_bot.api("getMe"))
    assert "SECRET" not in str(e.value)
