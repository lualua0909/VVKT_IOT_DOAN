// Chân nối theo docs/so-do-noi-day.md. Ảnh xám 160x120 để vừa RAM khi chạy chung Wi-Fi và Bluetooth.
#include "camera.h"

static const char CAM_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="vi"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Camera robot</title>
<body style="margin:0;padding:16px;background:#111;color:#eee;font-family:sans-serif;text-align:center">
<h1 style="font-size:20px">Camera OV7670</h1>
<img id="i" width="480" height="360" alt="Ảnh từ camera của robot" style="image-rendering:pixelated;max-width:100%;height:auto;background:#222">
<p id="s" role="status"></p><p><a href="/" style="color:#8cf">Về trang cấu hình</a></p>
<script>const i=document.getElementById('i'),s=document.getElementById('s');
function n(){i.src='/cam.bmp?'+Date.now()}
i.onload=()=>{s.textContent='';setTimeout(n,300)};
i.onerror=()=>{s.textContent='Không lấy được ảnh. Kiểm tra dây camera, đang thử lại...';setTimeout(n,2000)};n()</script>)HTML";

#if WOKWI
void camRoutes(WebServer &web) {
  web.on("/camera", HTTP_GET, [&web] { web.send(200, "text/plain; charset=utf-8", "Wokwi không có camera thật."); });
}
#else
#include <esp_camera.h>

// Khởi động lúc mở trang lần đầu, không lúc bật máy, để Bluetooth lấy RAM trước. Lỗi thì lần sau thử lại.
static bool camReady() {
  static bool ok = false;
  if (ok) return true;
  camera_config_t c = {};
  c.pin_pwdn = -1;  // PWDN nối GND
  c.pin_reset = -1;  // RET nối 3V3
  c.pin_xclk = 32;
  c.pin_sccb_sda = 21;
  c.pin_sccb_scl = 22;
  c.pin_d7 = 34, c.pin_d6 = 35, c.pin_d5 = 13, c.pin_d4 = 14;
  c.pin_d3 = 15, c.pin_d2 = 16, c.pin_d1 = 17, c.pin_d0 = 2;
  c.pin_vsync = 36, c.pin_href = 39, c.pin_pclk = 33;
  c.xclk_freq_hz = 10000000;  // 10 MHz cho dây cắm dài
  c.ledc_timer = LEDC_TIMER_3;  // tránh timer/kênh 0 mà còi (ledcAttach) đang dùng
  c.ledc_channel = LEDC_CHANNEL_7;
  c.pixel_format = PIXFORMAT_GRAYSCALE;
  c.frame_size = FRAMESIZE_QQVGA;
  c.fb_count = 1;
  c.fb_location = CAMERA_FB_IN_DRAM;
  c.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  c.sccb_i2c_port = 1;
  esp_err_t err = esp_camera_init(&c);
  ok = err == ESP_OK;
  Serial.printf("Camera OV7670: %s (RAM trống %u)\n", ok ? "ok" : esp_err_to_name(err), (unsigned)ESP.getFreeHeap());
  return ok;
}

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = v >> (8 * i); }

// Ảnh BMP 8 bit xám: trình duyệt nào cũng xem được, không cần nén JPEG (OV7670 không có JPEG).
static void sendBmp(WebServer &web) {
  if (!camReady()) {
    web.send(503, "text/plain; charset=utf-8", "Không mở được camera OV7670. Kiểm tra dây theo docs/so-do-noi-day.md");
    return;
  }
  camera_fb_t *fb = esp_camera_fb_get();
  if (fb) esp_camera_fb_return(fb);  // bỏ khung cũ nằm sẵn trong bộ đệm
  fb = esp_camera_fb_get();
  if (!fb || fb->len < fb->width * fb->height) {
    if (fb) esp_camera_fb_return(fb);
    web.send(503, "text/plain; charset=utf-8", "Camera không trả ảnh");
    return;
  }
  uint32_t w = fb->width, h = fb->height, row = (w + 3) & ~3u, off = 54 + 1024, size = off + row * h;
  uint8_t hd[54] = {'B', 'M'};
  put32(hd + 2, size), put32(hd + 10, off), put32(hd + 14, 40), put32(hd + 18, w), put32(hd + 22, h);
  hd[26] = 1, hd[28] = 8;
  put32(hd + 34, row * h), put32(hd + 46, 256);
  uint8_t pal[1024];
  for (int i = 0; i < 256; i++) pal[i * 4] = pal[i * 4 + 1] = pal[i * 4 + 2] = i, pal[i * 4 + 3] = 0;
  web.setContentLength(size);
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "image/bmp", "");
  web.sendContent((const char *)hd, sizeof hd);
  web.sendContent((const char *)pal, sizeof pal);
  static const char pad[3] = {};
  for (int y = h - 1; y >= 0; y--) {  // BMP lưu dòng dưới cùng trước
    web.sendContent((const char *)fb->buf + y * w, w);
    if (row > w) web.sendContent(pad, row - w);
  }
  esp_camera_fb_return(fb);
}

void camRoutes(WebServer &web) {
  web.on("/camera", HTTP_GET, [&web] { web.send_P(200, "text/html; charset=utf-8", CAM_PAGE); });
  web.on("/cam.bmp", HTTP_GET, [&web] { sendBmp(web); });
}
#endif
