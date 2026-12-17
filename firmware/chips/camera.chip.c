// Camera OV2640 (module ArduCAM Mini, SPI). CS mức thấp: đang quay, hiện cảnh đường giả lập.
#include "draw.h"

static void draw(bool on) {
  int cx = W / 2, horizon = H * 2 / 5;
  if (!on) {
    rect(0, 0, W, H, BG);
    ring(cx, H / 2, 0, 30, DARK);
    ring(cx, H / 2, 26, 30, GRAY);
    ring(cx, H / 2, 0, 14, RGB(20, 60, 110));
    ring(cx - 5, H / 2 - 5, 0, 4, WHITE);
    show();
    return;
  }
  rect(0, 0, W, horizon, RGB(96, 150, 210));
  for (int y = horizon; y < (int)H; y++) {
    int d = y - horizon + 1, half = 4 + d * 11 / 10;
    bool dash = (900 / d + frame) % 8 < 4;  // càng xa vạch càng ngắn
    for (int x = 0; x < (int)W; x++) {
      int off = abs(x - cx), w = 1 + d / 16;
      uint32_t c = off > half * 2 ? RGB(52, 92, 52) : RGB(70, 74, 82);
      if (abs(off - half) <= w && dash) c = WHITE;
      if (abs(off - half * 2) <= w) c = RGB(255, 205, 70);
      dot(x, y, c);
    }
  }
  rect(cx - 9, horizon + 4, 18, 13, RGB(190, 45, 45));  // xe phía trước
  rect(cx - 6, horizon + 6, 12, 4, RGB(150, 200, 235));
  rect(cx - 8, horizon + 17, 4, 3, BG);
  rect(cx + 4, horizon + 17, 4, 3, BG);
  ring(W - 9, 9, 0, 4, frame % 10 < 6 ? RED : BG);  // đèn REC
  show();
}

void chip_init(void) { begin("CS", INPUT_PULLUP, LOW, draw); }
