"""Hình camera giả lập cho màn hình robot: cắt web/road.mp4 thành các khung JPEG nhỏ, giữ sẵn trong RAM (khoảng 1 MB)."""
import functools
import pathlib
import time

import av

W, H, FPS = 320, 180, 10
PARTS = 3  # mỗi khung gửi thành 3 dải ngang, để ESP32 kịp đọc cảm ứng giữa hai lần vẽ


@functools.cache
def frames() -> list[list[bytes]]:
    enc = av.CodecContext.create("mjpeg", "w")
    enc.width, enc.height, enc.pix_fmt, enc.framerate = W, H // PARTS, "yuvj420p", FPS
    enc.thread_count = 1  # nhiều luồng thì bộ nén trả ảnh trễ
    enc.options = {"qmin": "5", "qmax": "5"}
    out = []
    with av.open(str(pathlib.Path(__file__).parent / "web" / "road.mp4")) as video:
        for frame in video.decode(video=0):
            if frame.time * FPS < len(out):
                continue
            rgb = frame.reformat(W, H, "rgb24").to_ndarray()
            strips = []
            for part in rgb.reshape(PARTS, H // PARTS, W, 3):
                strip = av.VideoFrame.from_ndarray(part, "rgb24").reformat(format="yuvj420p")
                strips.append(b"".join(bytes(p) for p in enc.encode(strip)))
            out.append(strips)
    return out


def frame_at(t: float) -> list[bytes]:
    all_frames = frames()
    return all_frames[int(t * FPS) % len(all_frames)]


if __name__ == "__main__":
    begin = time.monotonic()
    sizes = [len(p) for f in frames() for p in f]
    print(f"{len(frames())} khung, dải lớn nhất {max(sizes)} byte, tổng {sum(sizes)} byte, {time.monotonic() - begin:.1f} s")
