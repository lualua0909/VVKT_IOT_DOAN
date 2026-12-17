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
import main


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
def client(monkeypatch):
    main.robot = main.Robot()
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
            return SimpleNamespace(stop_reason="end_turn", content=[SimpleNamespace(type="text", text="xin chào")])

    monkeypatch.setattr(brain.anthropic, "AsyncAnthropic", Client)
    history = []
    with pytest.raises(brain.BrainError, match="hỏi lại"):
        asyncio.run(brain.ask(history, "chào", "", key="k", model=brain.MODELS[0], name="Robo"))
    assert history == []
