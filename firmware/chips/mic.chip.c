// Micro INMP441. WS mức cao: robot đang nghe, vạch âm lượng nhảy. Tiếng thật lấy từ trình duyệt.
#include "draw.h"

static void draw(bool on) {
  uint32_t c = on ? GREEN : GRAY;
  rect(0, 0, W, H, BG);
  ring(22, 16, 0, 8, c);
  rect(14, 16, 17, 14, c);
  ring(22, 30, 0, 8, c);
  for (int y = 28; y <= 43; y++)
    for (int x = 8; x <= 36; x++) {
      int d = (x - 22) * (x - 22) + (y - 28) * (y - 28);
      if (d >= 11 * 11 && d <= 14 * 14) dot(x, y, c);
    }
  rect(21, 42, 3, 9, c);
  rect(14, 51, 17, 3, c);
  for (int i = 0; i < 7; i++) {
    int h = on ? 6 + rand() % 40 : 4;
    rect(44 + i * 7, 32 - h / 2, 4, h, on ? GREEN : DARK);
  }
  show();
}

void chip_init(void) { begin("WS", INPUT_PULLDOWN, HIGH, draw); }
