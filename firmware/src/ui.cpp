#include "ui.h"
#include <Arduino.h>
#include <math.h>
#include <vector>
#include "Face.h"
#include "fonts.h"
#include "map_data.h"

LGFX_Sprite eyeCanvas;

namespace {
constexpr int W = 320, H = 240, BAR = 48;          // thanh nút dưới cùng
constexpr int EYE_H = 150, CAPTION_H = H - BAR - EYE_H;
constexpr int BANNER_H = 48, MAP_H = H - BAR - BANNER_H;
constexpr uint32_t BG = 0x0B1220u, PANEL = 0x1B2740u, TEXT = 0xF2F5FAu, MUTED = 0x9DB0CCu, CYAN = 0x35D6FFu,
                   GREEN = 0x21C87Au, AMBER = 0xFFB020u, RED = 0xFF4050u, BLUE = 0x2F7BFFu;

lgfx::LGFX_Device *tft;
LGFX_Sprite mapCanvas, camCanvas;
lgfx::VLWfont fontS, fontM, fontL;
lgfx::PointerWrapper dataS, dataM, dataL;
Face *face;

Screen screen = Screen::HOME;
Voice voice = Voice::IDLE;
int emotionPage = 0;
std::string address = "Đang kết nối Wi-Fi...", caption = "Chạm vào micro rồi nói";
bool serverOk = false;
int speed = 0, alertLevel = 0;
std::string alertText;
uint32_t adasAt = 0;

struct Named { const char *id, *label; };
const Named EMOTIONS[] = {  // cùng thứ tự với eEmotions của esp32-eyes
    {"Normal", "Bình thường"}, {"Angry", "Giận"}, {"Glee", "Hân hoan"}, {"Happy", "Vui"}, {"Sad", "Buồn"},
    {"Worried", "Lo lắng"}, {"Focused", "Tập trung"}, {"Annoyed", "Khó chịu"}, {"Surprised", "Ngạc nhiên"},
    {"Skeptic", "Hoài nghi"}, {"Frustrated", "Bực bội"}, {"Unimpressed", "Chán"}, {"Sleepy", "Buồn ngủ"},
    {"Suspicious", "Nghi ngờ"}, {"Squint", "Nheo mắt"}, {"Furious", "Nổi điên"}, {"Scared", "Sợ"}, {"Awe", "Thán phục"}};
static_assert(sizeof(EMOTIONS) / sizeof(*EMOTIONS) == EMOTIONS_COUNT, "thiếu nhãn cảm xúc");
const Named ACTIONS[] = {{"blink", "Nháy mắt"}, {"look_left", "Nhìn trái"}, {"look_right", "Nhìn phải"},
                         {"nod", "Gật đầu"}, {"shake", "Lắc đầu"}, {"sleep", "Ngủ"}};

// ---------- vẽ chung ----------
template <class F> void label(const F &font, const std::string &s, int x, int y, uint32_t fg, uint32_t bg,
                              lgfx::textdatum_t datum = lgfx::middle_center) {
  tft->setFont(&font);
  tft->setTextDatum(datum);
  tft->setTextColor(fg, bg);
  tft->drawString(s.c_str(), x, y);
}

void button(int x, int y, int w, int h, const std::string &s, uint32_t bg = PANEL, uint32_t fg = TEXT) {
  tft->fillRoundRect(x + 3, y + 3, w - 6, h - 6, 8, bg);
  label(fontS, s, x + w / 2, y + h / 2, fg, bg);
}

void drawMic() {
  static const char *names[] = {"Nói", "Nghe...", "Nghĩ...", "Trả lời"};
  static const uint32_t colors[] = {BLUE, RED, AMBER, GREEN};
  int i = (int)voice;
  button(240, H - BAR, 80, BAR, names[i], colors[i], i == 2 || i == 3 ? BG : TEXT);
}

// Cắt câu thành từng dòng vừa màn hình, ngắt ở khoảng trắng.
std::vector<std::string> wrap(const std::string &s, int width) {
  tft->setFont(&fontS);
  std::vector<std::string> lines;
  std::string line;
  for (size_t i = 0; i < s.size();) {
    size_t j = s.find(' ', i);
    if (j == std::string::npos) j = s.size();
    std::string word = s.substr(i, j - i), next = line.empty() ? word : line + " " + word;
    if (!line.empty() && tft->textWidth(next.c_str()) > width) {
      lines.push_back(line);
      line = word;
    } else {
      line = next;
    }
    i = j + 1;
  }
  if (!line.empty()) lines.push_back(line);
  return lines;
}

// ---------- mặt robot ----------
std::vector<std::string> captionLines;
size_t captionRow = 0;
uint32_t captionAt = 0;

bool alerting() { return alertLevel > 0 && millis() - adasAt < 3000; }

void drawCaption() {
  bool alert = alerting();
  uint32_t bg = !alert ? BG : alertLevel == 2 ? RED : AMBER, fg = alert && alertLevel == 1 ? BG : TEXT;
  tft->fillRect(0, EYE_H, W, CAPTION_H, bg);
  if (alert) {
    label(fontM, alertText, W / 2, EYE_H + CAPTION_H / 2, fg, bg);
    return;
  }
  bool two = captionRow + 1 < captionLines.size();
  for (int i = 0; i <= (int)two && captionRow + i < captionLines.size(); i++)
    label(fontS, captionLines[captionRow + i], W / 2, EYE_H + (two ? 11 + i * 20 : CAPTION_H / 2), fg, bg);
}

void setCaption(const std::string &s) {
  caption = s;
  captionLines = wrap(s, W - 12);
  captionRow = 0;
  captionAt = millis();
  if (screen == Screen::FACE) drawCaption();
}

void drawFace() {
  tft->fillScreen(BG);
  button(0, H - BAR, 80, BAR, "Menu");
  button(80, H - BAR, 80, BAR, "Cảm xúc");
  button(160, H - BAR, 80, BAR, "Cử chỉ");
  drawMic();
  drawCaption();
}

struct Look { int16_t at; float x, y; };
std::vector<Look> looks;  // chuỗi hướng nhìn đang diễn
size_t lookIndex = 0;
uint32_t actionAt = 0;

void faceLoop() {
  static bool wasAlert = false;
  static uint32_t frameAt = 0;
  uint32_t now = millis();
  if (now - frameAt < 33) return;
  frameAt = now;

  bool alert = alerting();
  if (alert != wasAlert) {
    wasAlert = alert;
    if (alert) face->Expression.GoTo_Scared();
    else uiEmotion(EMOTIONS[face->Behavior.CurrentEmotion].id);
    drawCaption();
  }
  if (!alert && captionLines.size() > captionRow + 2 && now - captionAt > 3500) {
    captionRow += 2;
    captionAt = now;
    drawCaption();
  }
  if (lookIndex < looks.size() && now - actionAt >= (uint32_t)looks[lookIndex].at) {
    face->Look.LookAt(looks[lookIndex].x, looks[lookIndex].y);
    if (++lookIndex == looks.size()) face->RandomLook = true;
  }
  face->Update();
  eyeCanvas.setPaletteColor(1, alert ? (alertLevel == 2 ? RED : AMBER) : voice == Voice::LISTENING ? GREEN : CYAN);
  eyeCanvas.pushSprite(tft, 0, 0);
}

// ---------- các trang chọn ----------
void drawHome() {
  tft->fillScreen(BG);
  label(fontM, "Xin chào!", W / 2, 24, TEXT, BG);
  tft->fillRoundRect(10, 50, 145, 130, 12, BLUE);
  tft->fillRoundRect(165, 50, 145, 60, 12, GREEN);
  tft->fillRoundRect(165, 120, 145, 60, 12, AMBER);
  // đôi mắt
  tft->fillRoundRect(46, 76, 30, 38, 8, TEXT);
  tft->fillRoundRect(88, 76, 30, 38, 8, TEXT);
  // ghim bản đồ
  tft->fillCircle(192, 74, 12, BG);
  tft->fillTriangle(181, 79, 203, 79, 192, 98, BG);
  tft->fillCircle(192, 74, 5, GREEN);
  // máy quay
  tft->fillRoundRect(177, 139, 22, 22, 4, BG);
  tft->fillTriangle(199, 150, 209, 141, 209, 159, BG);
  label(fontS, "Nói chuyện AI", 82, 148, TEXT, BLUE);
  label(fontS, "Bản đồ", 256, 80, BG, GREEN);
  label(fontS, "Camera", 256, 150, BG, AMBER);
  label(fontS, address, W / 2, 200, MUTED, BG);
  label(fontS, serverOk ? "Đã nối server AI" : "Chưa nối server AI", W / 2, 222, serverOk ? GREEN : AMBER, BG);
}

void drawGrid(const Named *items, int n, int cols, int rowH, int from = 0) {
  tft->fillScreen(BG);
  for (int i = 0; i < n; i++)
    button((i % cols) * (W / cols), (i / cols) * rowH, W / cols, rowH, items[from + i].label);
  button(0, H - BAR, W / 2, BAR, "Quay lại", PANEL, MUTED);
}

// ---------- bản đồ ----------
constexpr int ROUTE_N = sizeof(ROUTE) / sizeof(*ROUTE), STEP_N = sizeof(STEPS) / sizeof(*STEPS);
// shortcut: xe trên bản đồ chạy nhanh gấp 3 cho kịp demo; đặt 1 khi có GPS thật
constexpr float DEMO_SPEEDUP = 3;
constexpr float SCALE = 0.42f;  // điểm ảnh mỗi mét
float routeLen = 0, pos = 0, heading = 0;
int seg = 0, stepNow = 0, announced = -1;
float segStart = 0;
bool navStarted = false, navPaused = false;
uint32_t navAt = 0;

float segLen(int i) { return hypotf(ROUTE[i + 1].x - ROUTE[i].x, ROUTE[i + 1].y - ROUTE[i].y); }
// Chiều dài OSRM báo và chiều dài các đoạn thẳng lệch nhau chút ít, quy về cùng thước.
float stepAt(int i) { return STEPS[i].at * routeLen / STEPS[STEP_N - 1].at; }
int shownSpeed() { return millis() - adasAt < 3000 ? speed : navPaused || pos >= routeLen ? 0 : 50; }
const char *turnText(Turn t) {
  static const char *names[] = {"đi thẳng", "rẽ trái", "rẽ phải", "chếch sang trái", "chếch sang phải", "đi theo vòng xuyến", "đến nơi"};
  return names[t];
}

void navReset() {
  pos = segStart = 0;
  seg = stepNow = 0;
  announced = -1;
  navPaused = false;
  heading = atan2f(ROUTE[1].x - ROUTE[0].x, ROUTE[1].y - ROUTE[0].y);
  navAt = millis();
}

void navAdvance() {
  if (!navStarted) return;
  uint32_t now = millis();
  float dt = (now - navAt) / 1000.0f;
  navAt = now;
  if (navPaused || pos >= routeLen) return;
  pos = fminf(pos + shownSpeed() / 3.6f * DEMO_SPEEDUP * dt, routeLen);
  while (seg < ROUTE_N - 2 && pos > segStart + segLen(seg)) segStart += segLen(seg++);
  float want = atan2f(ROUTE[seg + 1].x - ROUTE[seg].x, ROUTE[seg + 1].y - ROUTE[seg].y);
  heading += remainderf(want - heading, 2 * (float)M_PI) * fminf(1, dt * 4);  // quay bản đồ từ từ

  while (stepNow < STEP_N - 1 && pos > stepAt(stepNow)) stepNow++;
  float left = stepAt(stepNow) - pos;
  const Step &s = STEPS[stepNow];
  if (s.turn == ARRIVE ? pos >= routeLen : left < 250 && announced != stepNow) {
    if (announced == stepNow) return;
    announced = stepNow;
    std::string street = *s.street ? std::string(" vào đường ") + s.street : "";
    if (s.turn == ARRIVE) onNavSay(std::string("Bạn đã đến ") + s.street + ".");
    else onNavSay((left > 75 ? "Sau " + std::to_string((int)(left / 50 + 0.5f) * 50) + " mét, " : std::string("Ngay bây giờ, ")) +
                  turnText(s.turn) + street + ".");
  }
}

// LovyanGFX vẽ nét dày bằng khử răng cưa, không hợp sprite bảng màu, nên tự vẽ bằng hai tam giác.
void thickLine(float x0, float y0, float x1, float y1, float r, int color) {
  float d = hypotf(x1 - x0, y1 - y0);
  if (d < 0.5f) return;
  float nx = (y1 - y0) / d * r, ny = (x0 - x1) / d * r;
  mapCanvas.fillTriangle(x0 + nx, y0 + ny, x0 - nx, y0 - ny, x1 + nx, y1 + ny, color);
  mapCanvas.fillTriangle(x1 + nx, y1 + ny, x0 - nx, y0 - ny, x1 - nx, y1 - ny, color);
  if (r >= 2) mapCanvas.fillCircle(x1, y1, r, color);
}

struct View {
  float cx, cy, c, s;
  void map(const Pt &p, float &x, float &y) const {
    float dx = p.x - cx, dy = p.y - cy;
    x = W / 2 + (dx * c - dy * s) * SCALE;
    y = MAP_H * 0.72f - (dx * s + dy * c) * SCALE;
  }
};

void polyline(const View &v, const Pt *pts, int n, float r, int color) {
  float x0, y0, x1, y1;
  v.map(pts[0], x0, y0);
  for (int i = 1; i < n; i++, x0 = x1, y0 = y1) {
    v.map(pts[i], x1, y1);
    if ((x0 < 0 && x1 < 0) || (x0 > W && x1 > W) || (y0 < 0 && y1 < 0) || (y0 > MAP_H && y1 > MAP_H)) continue;
    if (r < 1) mapCanvas.drawLine(x0, y0, x1, y1, color);
    else thickLine(x0, y0, x1, y1, r, color);
  }
}

void drawArrow(Turn t, int x, int y, uint32_t bg) {
  tft->fillRect(x - 20, y - 20, 40, 40, bg);
  if (t == ARRIVE) {
    tft->fillCircle(x, y - 4, 10, TEXT);
    tft->fillTriangle(x - 8, y + 1, x + 8, y + 1, x, y + 16, TEXT);
    tft->fillCircle(x, y - 4, 4, bg);
    return;
  }
  if (t == ROUNDABOUT) {
    tft->fillArc(x, y, 14, 10, 130, 50, TEXT);
    tft->fillTriangle(x + 4, y + 12, x + 18, y + 14, x + 14, y, TEXT);
    return;
  }
  int dir = t == LEFT || t == SLIGHT_LEFT ? -1 : t == STRAIGHT ? 0 : 1;
  bool slight = t == SLIGHT_LEFT || t == SLIGHT_RIGHT;
  if (dir == 0) {
    tft->fillRect(x - 3, y - 6, 6, 22, TEXT);
    tft->fillTriangle(x - 10, y - 4, x + 10, y - 4, x, y - 17, TEXT);
  } else if (slight) {
    tft->fillRect(x - dir * 5 - 3, y + 2, 6, 14, TEXT);
    tft->drawWideLine(x - dir * 5, y + 3, x + dir * 6, y - 8, 3, TEXT);
    tft->fillTriangle(x + dir * 14, y - 16, x + dir * 14, y - 1, x - dir * 1, y - 16, TEXT);
  } else {
    tft->fillRect(x - dir * 9 - 3, y - 6, 6, 22, TEXT);
    tft->fillRect(dir > 0 ? x - 12 : x - 4, y - 9, 16, 6, TEXT);
    tft->fillTriangle(x + dir * 4, y - 16, x + dir * 4, y + 4, x + dir * 17, y - 6, TEXT);
  }
}

void mapBanner(bool force) {
  static int lastStep = -1, lastDist = -1, lastLevel = -1;
  static std::string lastAlert;
  int level = alerting() ? alertLevel : 0;
  float left = stepAt(stepNow) - pos;
  int dist = left > 1000 ? (int)(left / 100) * 100 : (int)(left / 10) * 10;
  if (!force && lastStep == stepNow && lastDist == dist && lastLevel == level && (!level || lastAlert == alertText)) return;
  uint32_t bg = level == 2 ? RED : level == 1 ? AMBER : 0x14633Fu, fg = level == 1 ? BG : TEXT;
  if (force || lastLevel != level || lastStep != stepNow || level) tft->fillRect(0, 0, W, BANNER_H, bg);
  lastStep = stepNow; lastDist = dist; lastLevel = level; lastAlert = alertText;
  if (level) {
    label(fontM, alertText, W / 2, BANNER_H / 2, fg, bg);
    return;
  }
  const Step &s = STEPS[stepNow];
  drawArrow(s.turn, 26, BANNER_H / 2, bg);
  std::string d = pos >= routeLen ? "Đã đến nơi"
                  : dist >= 1000 ? std::to_string(dist / 1000) + "," + std::to_string(dist % 1000 / 100) + " km"
                                 : std::to_string(dist) + " m";
  tft->fillRect(52, 0, W - 52, 26, bg);
  label(fontM, d, 54, 14, fg, bg, lgfx::middle_left);
  std::string street = *s.street ? s.street : turnText(s.turn);
  label(fontS, street, 54, 36, fg, bg, lgfx::middle_left);
}

void mapBar(bool force) {
  static int lastSpeed = -1, lastLeft = -1;
  int v = shownSpeed(), left = (int)((routeLen - pos) / 100);
  if (force) {
    tft->fillRect(0, H - BAR, W, BAR, BG);
    button(0, H - BAR, 80, BAR, "Menu");
    drawMic();
  }
  if (force || v != lastSpeed) {
    tft->fillRect(82, H - BAR, 62, BAR, BG);
    label(fontL, std::to_string(v), 113, H - BAR + 17, alerting() && alertLevel == 2 ? RED : TEXT, BG);
    label(fontS, "km/h", 113, H - 8, MUTED, BG);
  }
  if (force || left != lastLeft) {
    tft->fillRect(146, H - BAR, 92, BAR, BG);
    label(fontM, std::to_string(left / 10) + "," + std::to_string(left % 10) + " km", 192, H - BAR + 16, TEXT, BG);
    label(fontS, std::to_string((int)ceilf(left * 0.1f / 40 * 60)) + " phút", 192, H - 11, MUTED, BG);
  }
  lastSpeed = v; lastLeft = left;
}

void mapLoop(bool force = false) {
  static uint32_t frameAt = 0;
  if (!force && millis() - frameAt < 80) return;
  frameAt = millis();
  float t = fminf(1, (pos - segStart) / fmaxf(1, segLen(seg)));
  View v{ROUTE[seg].x + (ROUTE[seg + 1].x - ROUTE[seg].x) * t, ROUTE[seg].y + (ROUTE[seg + 1].y - ROUTE[seg].y) * t,
         cosf(heading), sinf(heading)};
  static const float radius[] = {0.5f, 2, 3.5f};
  mapCanvas.fillScreen(0);
  for (const Road &r : ROADS) polyline(v, ROAD_PTS + r.first, r.count, radius[r.cls], 1 + r.cls);
  polyline(v, ROUTE, ROUTE_N, 4.5f, 4);
  int x = W / 2, y = MAP_H * 0.72f;
  mapCanvas.fillCircle(x, y, 13, 6);
  mapCanvas.fillTriangle(x, y - 11, x - 8, y + 8, x, y + 4, 5);
  mapCanvas.fillTriangle(x, y - 11, x + 8, y + 8, x, y + 4, 5);
  mapCanvas.pushSprite(tft, 0, BANNER_H);
  if (navPaused) label(fontM, " Tạm dừng ", W / 2, BANNER_H + 24, TEXT, PANEL);
  mapBanner(force);
  mapBar(force);
}

// ---------- camera ----------
constexpr int CAM_H = 180, CAM_PART_H = 60;
std::string camText;  // chữ đang hiện thay cho hình, rỗng khi đang có hình

// Ô giữa thanh dưới: cảnh báo hoặc tốc độ.
void camBar(bool force = false) {
  static std::string lastText;
  static int lastLevel = -1;
  int level = alerting() ? alertLevel : 0;
  std::string text = level ? alertText : speed && millis() - adasAt < 3000 ? std::to_string(speed) + " km/h" : "";
  if (!force && text == lastText && level == lastLevel) return;
  lastText = text;
  lastLevel = level;
  uint32_t bg = level == 2 ? RED : level == 1 ? AMBER : BG, fg = level == 1 ? BG : TEXT;
  tft->fillRect(82, H - BAR, 156, BAR, bg);
  auto lines = wrap(text, 150);
  for (size_t i = 0; i < lines.size() && i < 2; i++)
    label(fontS, lines[i], W / 2, H - BAR / 2 + (lines.size() > 1 ? (int)i * 20 - 10 : 0), fg, bg);
}

void drawCam() {
  tft->fillScreen(BG);
  button(0, H - BAR, 80, BAR, "Menu");
  drawMic();
  camBar(true);
  camText.clear();
  uiCamMessage(serverOk ? "Đang chờ hình từ server..." : "Chưa nối server AI");
}
}  // namespace

bool uiCamOpen() { return screen == Screen::CAMERA; }

void uiCamStrip(const uint8_t *jpg, size_t len, int part) {
  if (screen != Screen::CAMERA) return;
  // Giải mã vào RAM rồi đẩy một lượt: vẽ thẳng ra màn là 80 ô nhỏ mỗi dải, mỗi ô lại gửi lệnh đặt vùng vẽ.
  if (!camCanvas.drawJpg(jpg, len, 0, 0)) return;
  if (!camText.empty()) tft->fillRect(0, 0, W, CAM_H, BG);
  camText.clear();
  camCanvas.pushSprite(tft, 0, part * CAM_PART_H);
}

void uiCamMessage(const std::string &text) {
  if (screen != Screen::CAMERA || text == camText) return;
  camText = text;
  tft->fillRect(0, 0, W, CAM_H, BG);
  label(fontS, text, W / 2, CAM_H / 2, MUTED, BG);
}

void uiBegin(lgfx::LGFX_Device &display) {
  tft = &display;
  dataS.set(FONT_S, sizeof(FONT_S)); fontS.loadFont(&dataS);
  dataM.set(FONT_M, sizeof(FONT_M)); fontM.loadFont(&dataM);
  dataL.set(FONT_L, sizeof(FONT_L)); fontL.loadFont(&dataL);

  eyeCanvas.setColorDepth(1);
  eyeCanvas.createSprite(W, EYE_H);
  eyeCanvas.createPalette();
  eyeCanvas.setPaletteColor(0, BG);

  face = new Face(W, EYE_H, 40 * EYE_SCALE);
  face->EyeInterDistance = 14;
  face->RandomBehavior = false;
  face->Blink.Timer.SetIntervalMillis(4000);
  uiEmotion("Normal");

  for (int i = 0; i < ROUTE_N - 1; i++) routeLen += segLen(i);
  setCaption(caption);
  uiShow(Screen::HOME);
}

// ---------- điều khiển bằng nút SW của joystick (màn không có cảm ứng) ----------
struct Box { int x, y, w, h; };
static bool focusOn = false;  // chỉ hiện khung chọn sau lần nhấn nút đầu tiên
static int focus = 0;

// Các vùng bấm được của từng màn, khớp với uiTap.
static int targets(Box *b) {
  int n = 0;
  auto bar = [&](int x, int w) { b[n++] = {x, H - BAR, w, BAR}; };
  switch (screen) {
    case Screen::HOME: b[n++] = {0, 50, W / 2, 130}; b[n++] = {W / 2, 50, W / 2, 65}; b[n++] = {W / 2, 115, W / 2, 65}; break;
    case Screen::FACE: b[n++] = {0, 0, W, H - BAR}; for (int x = 0; x < W; x += 80) bar(x, 80); break;
    case Screen::EMOTIONS:
      for (int i = 0; i < 9; i++) b[n++] = {i % 3 * (W / 3), i / 3 * 64, W / 3, 64};
      bar(0, W / 2), bar(W / 2, W / 2);
      break;
    case Screen::ACTIONS:
      for (int i = 0; i < 6; i++) b[n++] = {i % 2 * (W / 2), i / 2 * 64, W / 2, 64};
      bar(0, W / 2);
      break;
    case Screen::MAP: b[n++] = {0, 0, W, H - BAR}; bar(0, 80), bar(240, 80); break;
    case Screen::CAMERA: bar(0, 80), bar(240, 80); break;
  }
  return n;
}

// Khung 2 px nằm trong khe 3 px giữa các nút nên xoá bằng màu nền được.
static void drawFocus(uint32_t c) {
  Box b[12];
  if (!focusOn || focus >= targets(b)) return;
  tft->drawRect(b[focus].x + 1, b[focus].y + 1, b[focus].w - 2, b[focus].h - 2, c);
  tft->drawRect(b[focus].x + 2, b[focus].y + 2, b[focus].w - 4, b[focus].h - 4, c);
}

void uiFocusNext() {
  Box b[12];
  drawFocus(BG);
  if (focusOn) focus = (focus + 1) % targets(b);
  focusOn = true;
  drawFocus(CYAN);
}

void uiFocusSelect() {
  Box b[12];
  if (!focusOn || focus >= targets(b)) return uiFocusNext();
  uiTap(b[focus].x + b[focus].w / 2, b[focus].y + b[focus].h / 2);
}

void uiShow(Screen s) {
  if (s != screen) focus = 0;
  screen = s;
  // Sprite bản đồ chiếm 23 KB, chỉ giữ khi đang xem để chừa RAM cho Bluetooth.
  if (s != Screen::MAP) mapCanvas.deleteSprite();
  if (s != Screen::CAMERA) camCanvas.deleteSprite();  // 38 KB
  switch (s) {
    case Screen::HOME: drawHome(); break;
    case Screen::FACE: drawFace(); break;
    case Screen::EMOTIONS:
      drawGrid(EMOTIONS, 9, 3, 64, emotionPage * 9);
      button(W / 2, H - BAR, W / 2, BAR, emotionPage ? "Trang trước" : "Trang sau", BLUE);
      break;
    case Screen::ACTIONS: drawGrid(ACTIONS, 6, 2, 64); break;
    case Screen::CAMERA:
      camCanvas.setColorDepth(16);
      if (!camCanvas.createSprite(W, CAM_PART_H)) {
        Serial.println("Không đủ RAM cho camera");
        uiShow(Screen::HOME);
        return;
      }
      drawCam();
      break;
    case Screen::MAP: {
      static const uint32_t palette[] = {0x101A2Bu, 0x2A3B57u, 0x3A4F73u, 0x56709Au, 0x2F9BFFu, 0x0B1220u, 0xFFFFFFu};
      mapCanvas.setColorDepth(4);
      if (!mapCanvas.createSprite(W, MAP_H)) {
        Serial.println("Không đủ RAM cho bản đồ");
        uiShow(Screen::HOME);
        return;
      }
      mapCanvas.createPalette();
      for (int i = 0; i < 7; i++) mapCanvas.setPaletteColor(i, palette[i]);
      if (!navStarted) {
        navStarted = true;
        navReset();
      }
      mapLoop(true);
    }
  }
}

void uiLoop() {
  navAdvance();
  if (screen == Screen::FACE) faceLoop();
  else if (screen == Screen::MAP) mapLoop();
  else if (screen == Screen::CAMERA) camBar();
  static uint32_t at = 0;
  if (millis() - at > 200) {  // mặt và bản đồ vẽ đè lên khung, vẽ lại cho chắc
    at = millis();
    drawFocus(CYAN);
  }
}

void uiTap(int x, int y) {
  bool bar = y >= H - BAR;
  switch (screen) {
    case Screen::HOME:
      if (y >= 50 && y < 180) uiShow(x < W / 2 ? Screen::FACE : y < 115 ? Screen::MAP : Screen::CAMERA);
      break;
    case Screen::FACE:
      if (!bar) uiAction("blink");
      else if (x < 80) uiShow(Screen::HOME);
      else if (x < 160) uiShow(Screen::EMOTIONS);
      else if (x < 240) uiShow(Screen::ACTIONS);
      else onMicTap();
      break;
    case Screen::EMOTIONS:
      if (bar && x >= W / 2) {
        emotionPage = !emotionPage;
        uiShow(Screen::EMOTIONS);
      } else {
        if (!bar) uiEmotion(EMOTIONS[emotionPage * 9 + y / 64 * 3 + x * 3 / W].id);
        uiShow(Screen::FACE);
      }
      break;
    case Screen::ACTIONS:
      if (bar && x >= W / 2) break;
      uiShow(Screen::FACE);
      if (!bar) uiAction(ACTIONS[y / 64 * 2 + x * 2 / W].id);
      break;
    case Screen::MAP:
      if (bar && x < 80) uiShow(Screen::HOME);
      else if (bar && x >= 240) onMicTap();
      else if (!bar && pos >= routeLen) navReset();
      else if (!bar) navPaused = !navPaused;
      break;
    case Screen::CAMERA:
      if (bar && x < 80) uiShow(Screen::HOME);
      else if (bar && x >= 240) onMicTap();
      break;
  }
}

void uiVoice(Voice v) {
  if (voice == v) return;
  voice = v;
  if (screen == Screen::FACE || screen == Screen::MAP || screen == Screen::CAMERA) drawMic();
  if (v == Voice::THINKING) uiAction("think");
}

void uiCaption(const std::string &text) { setCaption(text); }

void uiStatus(const std::string &a, bool ok) {
  if (a == address && ok == serverOk) return;
  address = a;
  serverOk = ok;
  if (screen == Screen::HOME) drawHome();
}

bool uiEmotion(const std::string &name) {
  for (int i = 0; i < EMOTIONS_COUNT; i++)
    if (name == EMOTIONS[i].id) {
      face->Behavior.GoToEmotion((eEmotions)i);
      return true;
    }
  return false;
}

bool uiAction(const std::string &name) {
  if (name == "blink") {
    face->DoBlink();
    return true;
  }
  // LookAt: x dương là sang trái, y dương là lên (theo cách esp32-eyes tính toạ độ màn hình)
  if (name == "look_left") looks = {{0, 0.7f, 0}, {1200, 0, 0}};
  else if (name == "look_right") looks = {{0, -0.7f, 0}, {1200, 0, 0}};
  else if (name == "nod") looks = {{0, 0, -0.7f}, {350, 0, 0.4f}, {700, 0, -0.7f}, {1050, 0, 0}};
  else if (name == "shake") looks = {{0, 0.7f, 0}, {350, -0.7f, 0}, {700, 0.7f, 0}, {1050, 0, 0}};
  else if (name == "think") looks = {{0, -0.5f, 0.6f}, {2500, 0, 0}};
  else if (name == "sleep") {
    looks = {{0, 0, -0.5f}, {3000, 0, 0}};
    uiEmotion("Sleepy");
  } else return false;
  face->RandomLook = false;
  lookIndex = 0;
  actionAt = millis();
  return true;
}

void uiAdas(int v, int level, const std::string &alert) {
  bool changed = level != alertLevel || alert != alertText;
  speed = v;
  alertLevel = level;
  alertText = alert;
  adasAt = millis();
  if (changed && screen == Screen::FACE) drawCaption();
}

std::string uiNavSummary() {
  if (!navStarted) return "chưa bật dẫn đường";
  if (pos >= routeLen) return "đã đến Landmark 81";
  const Step &s = STEPS[stepNow];
  return "đang dẫn từ Nhà thờ Đức Bà đến Landmark 81, còn " + std::to_string((int)((routeLen - pos) / 100) * 100) +
         " m, tiếp theo " + turnText(s.turn) + (*s.street ? std::string(" vào ") + s.street : "") + " sau " +
         std::to_string((int)(stepAt(stepNow) - pos)) + " m" + (navPaused ? " (đang tạm dừng)" : "");
}
