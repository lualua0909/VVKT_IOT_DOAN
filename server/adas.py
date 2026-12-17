"""Cảnh báo lái xe. Số liệu tốc độ, khoảng cách, làn đường là KỊCH BẢN GIẢ LẬP, không phải nhận diện từ video.

Muốn dùng model thật: thay sample() bằng kết quả nhận diện, giữ nguyên assess().
"""
from dataclasses import dataclass

SPEED_LIMIT = 80  # km/h
LOOP = 49.0       # giây, bằng 4 lần lặp video

# (giây, tốc độ km/h, khoảng cách xe trước m, độ lệch làn: -1 sát vạch trái, +1 sát vạch phải)
SCRIPT = [(0, 58, 70, 0), (8, 63, 62, 0), (12, 63, 30, 0), (18, 63, 30, 0), (22, 62, 66, 0), (26, 66, 72, 0.1),
          (29, 66, 72, 0.85), (33, 66, 72, 0.85), (35, 66, 74, 0), (39, 92, 88, 0), (44, 92, 88, 0), (49, 58, 70, 0)]


@dataclass
class Sample:
    speed: int
    distance: int
    lane: float


def sample(t: float) -> Sample:
    t %= LOOP
    for a, b in zip(SCRIPT, SCRIPT[1:]):
        if t <= b[0]:
            k = (t - a[0]) / (b[0] - a[0])
            speed, distance, lane = (x + (y - x) * k for x, y in zip(a[1:], b[1:]))
            return Sample(round(speed), round(distance), round(lane, 2))
    raise AssertionError("SCRIPT phải phủ hết LOOP")


def min_gap(speed: float) -> int:
    """Khoảng cách tối thiểu (m) theo Điều 11 Thông tư 38/2024/TT-BGTVT, đường khô ráo.

    Dưới 60 km/h thông tư không cho số cụ thể, ở đây tạm dùng 35 m như mức 60 km/h.
    """
    for top, gap in ((60, 35), (80, 55), (100, 70), (120, 100)):
        if speed <= top:
            return gap
    return 100


def assess(s: Sample) -> dict:
    """Trả về cảnh báo nặng nhất. level: 0 an toàn, 1 chú ý, 2 nguy hiểm."""
    gap = min_gap(s.speed)
    if s.distance < gap:
        kind, level = "gap", 2
        alert = f"GẦN QUÁ! {s.distance // 5 * 5} m / {gap} m"
        speech = f"Cảnh báo! Bạn đang quá gần xe phía trước. Khoảng cách tối thiểu là {gap} mét."
    elif abs(s.lane) > 0.6:
        side = "phải" if s.lane > 0 else "trái"
        kind, level, alert, speech = "lane", 1, f"LỆCH LÀN BÊN {side.upper()}", f"Chú ý, xe đang lệch sang {side}."
    elif s.speed > SPEED_LIMIT:
        kind, level, alert = "speed", 1, f"QUÁ TỐC ĐỘ {SPEED_LIMIT} km/h"
        speech = f"Bạn đang chạy quá tốc độ. Giới hạn là {SPEED_LIMIT} ki lô mét trên giờ."
    else:
        kind = alert = speech = ""
        level = 0
    return {"speed": s.speed, "distance": s.distance, "lane": s.lane, "min_gap": gap, "limit": SPEED_LIMIT,
            "kind": kind, "level": level, "alert": alert, "speech": speech}
