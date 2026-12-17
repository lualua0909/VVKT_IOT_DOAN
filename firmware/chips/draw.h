// Vẽ hình đơn giản lên màn hình nhỏ của custom chip Wokwi. Dùng chung cho micro, loa, camera.
#pragma once
#include <stdbool.h>
#include <stdlib.h>
#include "wokwi-api.h"

#define RGB(r, g, b) (0xFF000000u | (b) << 16 | (g) << 8 | (r))
#define BG RGB(11, 18, 32)
#define GRAY RGB(139, 151, 173)
#define DARK RGB(36, 48, 74)
#define GREEN RGB(33, 200, 122)
#define CYAN RGB(53, 214, 255)
#define RED RGB(255, 90, 90)
#define WHITE RGB(242, 245, 250)

static uint32_t W, H, *px;
static buffer_t fb;

static void dot(int x, int y, uint32_t c) {
  if (x >= 0 && y >= 0 && x < (int)W && y < (int)H) px[y * W + x] = c;
}
static void rect(int x, int y, int w, int h, uint32_t c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) dot(i, j, c);
}
// Vành tròn từ bán kính a đến b; a = 0 là hình tròn đặc.
static void ring(int cx, int cy, int a, int b, uint32_t c) {
  for (int y = -b; y <= b; y++)
    for (int x = -b; x <= b; x++) {
      int d = x * x + y * y;
      if (d >= a * a && d <= b * b) dot(cx + x, cy + y, c);
    }
}
static void show(void) { buffer_write(fb, 0, px, W * H * 4); }

// Chân trạng thái đổi mức thì vẽ lại; đang hoạt động thì vẽ tiếp mỗi 100 ms.
static pin_t statePin;
static uint32_t onLevel, frame;
static timer_t timer;
static void (*paint)(bool on);

static void tick(void *u) {
  frame++;
  paint(true);
}
static void changed(void *u, pin_t pin, uint32_t value) {
  if (value == onLevel) {
    timer_start(timer, 100000, true);
  } else {
    timer_stop(timer);
    paint(false);
  }
}
static void begin(const char *pin, uint32_t mode, uint32_t level, void (*fn)(bool)) {
  fb = framebuffer_init(&W, &H);
  px = malloc(W * H * 4);
  paint = fn;
  onLevel = level;
  statePin = pin_init(pin, mode);
  timer_config_t t = {.callback = tick};
  timer = timer_init(&t);
  pin_watch_config_t w = {.edge = BOTH, .pin_change = changed};
  pin_watch(statePin, &w);
  paint(false);
}
