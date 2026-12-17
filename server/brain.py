"""Hỏi AI qua OpenRouter, nhận giọng nói (Whisper) và đọc câu trả lời (Edge TTS)."""
import asyncio
import io
import json
import logging
import os
import pathlib
import tempfile
import time
import wave

import anthropic
import av
import edge_tts
from faster_whisper import WhisperModel

log = logging.getLogger("robot")

MODELS = ("openrouter/free", "meta/muse-ember-1.1:free", "nvidia/nemotron-3.5-super-vl:free")  # phải hỗ trợ structured_outputs
VOICES = ("vi-VN-HoaiMyNeural", "vi-VN-NamMinhNeural", "Linh")
EMOTIONS = ["Normal", "Angry", "Glee", "Happy", "Sad", "Worried", "Focused", "Annoyed", "Surprised", "Skeptic",
            "Frustrated", "Unimpressed", "Sleepy", "Suspicious", "Squint", "Furious", "Scared", "Awe"]
ACTIONS = ["none", "blink", "look_left", "look_right", "nod", "shake", "sleep", "open_map", "open_chat"]

SCHEMA = {
    "type": "object",
    "properties": {"reply": {"type": "string"}, "emotion": {"type": "string", "enum": EMOTIONS},
                   "action": {"type": "string", "enum": ACTIONS}},
    "required": ["reply", "emotion", "action"],
    "additionalProperties": False,
}
SYSTEM = """Bạn là {name}, robot trợ lý nhỏ gắn trên táp lô ô tô, có màn hình hiện đôi mắt và bản đồ.
Người dùng nói chuyện với bạn bằng giọng nói khi đang lái xe, câu trả lời sẽ được đọc thành tiếng.

- reply: trả lời bằng tiếng Việt, thân thiện, 1 đến 2 câu ngắn. Chỉ dùng chữ thường để đọc: không emoji, không markdown, không liệt kê.
- emotion: cảm xúc hiện trên đôi mắt, hợp với câu trả lời.
- action: cử chỉ kèm theo. Chọn open_map khi người dùng muốn xem bản đồ hoặc dẫn đường, open_chat khi muốn quay lại gương mặt, còn lại chọn cử chỉ hợp ngữ cảnh hoặc none.

Câu của người dùng do máy nhận giọng nói nên có thể sai chính tả, hãy tự hiểu theo ngữ cảnh.
Mỗi tin nhắn kèm trạng thái xe. Chỉ nhắc tới nó khi người dùng hỏi hoặc khi có nguy hiểm. Bạn không điều khiển được xe."""


class BrainError(Exception):
    """Lỗi có câu thông báo tiếng Việt để hiện và đọc cho người dùng."""


_whisper = None


def load_whisper() -> WhisperModel:
    global _whisper
    if _whisper is None:
        _whisper = WhisperModel(os.getenv("WHISPER_MODEL", "small"), device="cpu", compute_type="int8")
    return _whisper


def pcm_to_wav(pcm: bytes, rate: int) -> bytes:
    out = io.BytesIO()
    with wave.open(out, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm[: len(pcm) // 2 * 2])
    return out.getvalue()


def transcribe(audio: bytes) -> str:
    """audio: file âm thanh bất kỳ (webm từ trình duyệt, wav từ Bluetooth)."""
    segments, _ = load_whisper().transcribe(io.BytesIO(audio), language="vi", vad_filter=True, beam_size=3,
                                             hotwords="Robo, Landmark 81, Nguyễn Hữu Cảnh, rẽ trái, rẽ phải")
    return " ".join(s.text.strip() for s in segments).strip()


async def ask(history: list, text: str, car: str, *, key: str, model: str, name: str) -> dict:
    """Thêm lượt hỏi đáp vào history khi thành công."""
    user = {"role": "user", "content": f"[Trạng thái xe: {car}]\n{text}"}
    key = key or os.getenv("OPENROUTER_API_KEY", "")
    if not key:
        raise BrainError("Chưa có API key. Bạn nhập key trong trang cấu hình của robot nhé.")
    try:
        client = anthropic.AsyncAnthropic(api_key=key, base_url="https://openrouter.ai/api", timeout=30)
        first = model if model in MODELS else MODELS[0]
        tries = [first, *(m for m in MODELS if m != first)]
        for i, m in enumerate(tries):
            last = i == len(tries) - 1
            try:
                r = await client.messages.create(
                    model=m,
                    max_tokens=2000,
                    system=SYSTEM.format(name=name),
                    messages=[*history, user],
                    output_config={"effort": "low", "format": {"type": "json_schema", "schema": SCHEMA}},
                )
            except anthropic.NotFoundError as e:  # model miễn phí bị OpenRouter gỡ: thử model kế tiếp
                if last:
                    raise
                log.warning("Model %s không dùng được (%s), chuyển sang %s", m, e.message, tries[i + 1])
                continue
            if r.stop_reason == "refusal":
                raise BrainError("Câu này mình không trả lời được, bạn hỏi câu khác nhé.")
            raw = next((b.text for b in r.content if b.type == "text"), "")
            try:
                if r.stop_reason == "max_tokens":
                    raise ValueError("hết max_tokens")
                answer = json.loads(raw)
                break
            except ValueError as e:  # openrouter/free có lúc chọn trúng model trả lời quá dài hoặc sai JSON
                log.warning("Model %s (%s) trả lời hỏng: %s %r", m, r.model, e, raw[:200])
                if last:
                    raise BrainError("AI trả lời lỗi, bạn hỏi lại nhé.") from e
    except anthropic.AuthenticationError as e:
        raise BrainError("API key không đúng. Bạn kiểm tra lại trong trang cấu hình nhé.") from e
    except anthropic.RateLimitError as e:
        raise BrainError("AI miễn phí đang quá tải hoặc đã hết lượt hôm nay, bạn thử lại sau nhé.") from e
    except anthropic.APIStatusError as e:
        log.error("OpenRouter %s: %s", e.status_code, e.message)
        if e.status_code == 402:
            raise BrainError("Tài khoản OpenRouter hết tiền. Bạn nạp thêm ở openrouter.ai nhé.") from e
        raise BrainError("AI báo lỗi, bạn xem chi tiết trong cửa sổ server nhé.") from e
    except anthropic.APIConnectionError as e:
        raise BrainError("Không nối được tới OpenRouter. Bạn kiểm tra internet nhé.") from e
    history += [user, {"role": "assistant", "content": raw}]
    del history[:-20]  # giữ 10 lượt gần nhất
    return answer


_edge_down_until = 0.0


async def edge_voice(text: str, voice: str) -> bytes:
    """MP3 từ Edge TTS. Dịch vụ không chính thức, có lúc nhận yêu cầu rồi im lặng, nên chỉ chờ tiếng đầu tiên 3 giây."""
    out = bytearray()
    async with asyncio.timeout(3) as limit:
        async for chunk in edge_tts.Communicate(text, voice).stream():
            if chunk["type"] == "audio":
                out += chunk["data"]
                limit.reschedule(asyncio.get_running_loop().time() + 3)
    return bytes(out)


async def mac_voice(text: str) -> bytes:
    """WAV từ giọng Linh có sẵn trong macOS, không cần mạng."""
    with tempfile.TemporaryDirectory() as d:
        wav = pathlib.Path(d, "a.wav")
        p = await asyncio.create_subprocess_exec("say", "-v", "Linh", "--data-format=LEI16@22050", "-o", str(wav), "--", text)
        await p.wait()
        return wav.read_bytes()


async def speak(text: str, voice: str) -> bytes:
    global _edge_down_until
    if voice != "Linh" and time.monotonic() > _edge_down_until:
        try:
            return await edge_voice(text, voice if voice in VOICES else VOICES[0])
        except Exception as e:
            log.warning("Edge TTS lỗi (%r), dùng giọng Linh trong 2 phút", e)
            _edge_down_until = time.monotonic() + 120
    try:
        return await mac_voice(text)
    except OSError as e:  # không phải macOS, hoặc chưa cài giọng Linh
        raise BrainError("Không tạo được giọng đọc, kiểm tra internet.") from e


def audio_to_pcm(audio: bytes, rate: int) -> bytes:
    """PCM 16 bit mono cho loa Bluetooth."""
    resampler = av.AudioResampler("s16", "mono", rate)
    out = bytearray()
    with av.open(io.BytesIO(audio)) as f:
        for frame in [*f.decode(audio=0), None]:
            for r in resampler.resample(frame):
                out += bytes(r.planes[0])[: r.samples * 2]
    return bytes(out)
