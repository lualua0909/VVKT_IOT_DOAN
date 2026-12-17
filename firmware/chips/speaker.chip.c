// Loa kèm mạch khuếch đại MAX98357A. SD mức cao: đang phát, sóng âm lan ra. Tiếng thật phát ở trình duyệt.
#include "draw.h"

static void draw(bool on) {
  rect(0, 0, W, H, BG);
  ring(30, 32, 0, 25, DARK);
  ring(30, 32, 22, 25, GRAY);
  ring(30, 32, 0, on ? 10 + frame % 2 * 3 : 10, on ? CYAN : GRAY);
  for (int i = 0; on && i < 3; i++) {
    if (i > (int)(frame % 4)) break;
    int r = 34 + i * 10;
    for (int y = 6; y < 58; y++)
      for (int x = 56; x < (int)W; x++) {
        int dx = x - 30, dy = y - 32, d = dx * dx + dy * dy;
        if (d >= r * r && d <= (r + 3) * (r + 3) && abs(dy) < dx) dot(x, y, CYAN);
      }
  }
  show();
}

void chip_init(void) { begin("SD", INPUT_PULLDOWN, HIGH, draw); }
