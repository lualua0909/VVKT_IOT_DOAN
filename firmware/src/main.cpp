// Robot trợ lý trên ô tô: màn hình cảm ứng + Wi-Fi + (mạch thật) mic/loa Bluetooth.
// Phần nhận giọng nói, hỏi AI và đọc câu trả lời nằm ở server/.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <LovyanGFX.hpp>
#include <WebSocketsClient.h>
#include <WiFi.h>
#include <Wire.h>
#include "bt_audio.h"
#include "config.h"
#include "ui.h"

// Chân nối, xem docs/so-do-noi-day.md
constexpr int PIN_SCK = 18, PIN_MOSI = 23, PIN_MISO = 19, PIN_CS = 5, PIN_DC = 27, PIN_RST = 26,
              PIN_SDA = 21, PIN_SCL = 22;

#if WOKWI
// Micro, loa, camera trong Wokwi là custom chip (firmware/chips), mỗi chip có một chân báo trạng thái.
// shortcut: chân chỉ bật tắt, không truyền I2S hay ảnh thật; muốn dùng module thật thì phải viết driver.
constexpr int PIN_MIC_WS = 25, PIN_SPK_SD = 4, PIN_CAM_CS = 13;
void setPeripheral(int pin, bool high) { digitalWrite(pin, high); }
#else
constexpr int PIN_MIC_WS = -1, PIN_SPK_SD = -1, PIN_CAM_CS = -1;
void setPeripheral(int, bool) {}  // mạch thật dùng mic và loa của trình duyệt (USE_BT=0)
// Màn đỏ 2,8" dùng cảm ứng điện trở XPT2046, chung SPI với màn hình. Còi thụ động HW-508 kêu bíp.
constexpr int PIN_TOUCH_CS = 4, PIN_BUZZER = 25;
// Nút SW của joystick (nối xuống GND khi nhấn). G12 là chân strap nhưng SW hở lúc bật máy nên không ảnh hưởng.
// VRx/VRy không nối: chân ADC1 đã dành cho camera, ADC2 không đọc được khi bật Wi-Fi.
constexpr int PIN_JOY_SW = 12;
#endif

void beep(int hz, int ms) {
#if !WOKWI
  ledcWriteTone(PIN_BUZZER, hz);
  delay(ms);  // shortcut: chặn loop trong lúc kêu, chỉ dùng tiếng bíp ngắn
  ledcWriteTone(PIN_BUZZER, 0);
#endif
}

struct Display : lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 panel;
  lgfx::Bus_SPI bus;
#if !WOKWI
  lgfx::Touch_XPT2046 touch;
#endif
  Display() {
    auto b = bus.config();
    b.spi_host = VSPI_HOST;
    b.freq_write = WOKWI ? 40000000 : 5000000;  // dây cái–cái dài chạy 40 MHz làm hỏng dữ liệu: màn trắng / hình rác
    b.freq_read = 16000000;
    b.pin_sclk = PIN_SCK;
    b.pin_mosi = PIN_MOSI;
    b.pin_miso = PIN_MISO;
    b.pin_dc = PIN_DC;
    bus.config(b);
    panel.setBus(&bus);
    auto p = panel.config();
    p.pin_cs = PIN_CS;
    p.pin_rst = PIN_RST;
#if !WOKWI
    // Màn đỏ 2,8" (TPM408) thật: bộ nhớ chip nằm ngang sẵn, thử trên mạch thấy chế độ xoay MV chạy chữ theo cạnh ngắn.
    p.memory_width = p.panel_width = 320;
    p.memory_height = p.panel_height = 240;
#endif
    panel.config(p);
#if !WOKWI
    auto t = touch.config();
    t.spi_host = VSPI_HOST;
    t.pin_sclk = PIN_SCK;
    t.pin_mosi = PIN_MOSI;
    t.pin_miso = PIN_MISO;
    t.pin_cs = PIN_TOUCH_CS;
    t.freq = 1000000;
    t.bus_shared = true;
    // Số thô của XPT2046 ở hai mép màn; lệch thì đọc Serial lúc chạm vào góc để chỉnh.
    t.x_min = 300, t.x_max = 3900, t.y_min = 200, t.y_max = 3800;
    touch.config(t);
    panel.setTouch(&touch);
#endif
    setPanel(&panel);
  }
} tft;

WebSocketsClient ws;
DNSServer dns;
bool serverOk = false, apMode = false, netReady = false, listening = false;
int camLeft = 0;  // số dải hình còn chờ của khung đã xin
String address, apPass;

#if !WOKWI
// ---------- cảm ứng XPT2046 (mạch thật) ----------
bool readTouch(int &x, int &y) {
  lgfx::touch_point_t tp;
  if (!tft.getTouch(&tp)) return false;
  x = constrain(tp.x, 0, 319);
  y = constrain(tp.y, 0, 239);
  if (config.touchFlip & 1) x = 319 - x;
  if (config.touchFlip & 2) y = 239 - y;
  return true;
}
#else
// ---------- cảm ứng FT6206 (Wokwi) ----------
bool readTouch(int &x, int &y) {
  Wire.beginTransmission(0x38);
  Wire.write(0);
  if (Wire.endTransmission() || Wire.requestFrom(0x38, 7) != 7) return false;
  uint8_t r[7];
  Wire.readBytes(r, 7);
  int touches = r[2] & 0x0F;
  if (touches == 0 || touches > 2) return false;
  int rx = (r[3] & 0x0F) << 8 | r[4], ry = (r[5] & 0x0F) << 8 | r[6];
  x = constrain(319 - ry, 0, 319);  // cảm ứng tính theo chiều dọc, màn hình đang nằm ngang
  y = constrain(rx, 0, 239);
  if (config.touchFlip & 1) x = 319 - x;
  if (config.touchFlip & 2) y = 239 - y;
  return true;
}
#endif

void touchLoop() {
  static uint32_t at = 0;
  static bool down = false;
  static int misses = 0;
  if (millis() - at < 20) return;
  at = millis();
  int x, y;
  if (readTouch(x, y)) {
    misses = 0;
    if (!down) {
      Serial.printf("cham %d,%d\n", x, y);
      beep(2500, 50);
      uiTap(x, y);
    }
    down = true;
  } else if (down && ++misses > 2) {  // chống dội
    down = false;
  }
}

#if !WOKWI
// Nhấn ngắn: chuyển sang nút kế. Nhấn giữ 0,6 s: bấm nút đang chọn.
void joyLoop() {
  static uint32_t downAt = 0, at = 0;
  static bool down = false, fired = false;
  if (millis() - at < 20) return;  // chống dội
  at = millis();
  bool now = digitalRead(PIN_JOY_SW) == LOW;
  if (now && !down) downAt = millis(), fired = false;
  if (now && !fired && millis() - downAt > 600) {
    fired = true;
    Serial.println("joystick: giu");
    beep(2500, 60);
    uiFocusSelect();
  }
  if (!now && down && !fired) {
    Serial.println("joystick: nhan");
    beep(2000, 40);
    uiFocusNext();
  }
  down = now;
}
#endif

// ---------- giao tiếp với server ----------
void send(const JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  ws.sendTXT(out);
}

void sendHello() {
  JsonDocument d;
  d["type"] = "hello";
  d["apiKey"] = config.apiKey;
  d["model"] = config.model;
  d["name"] = config.name;
  d["voice"] = config.voice;
  d["rate"] = btRate();
  send(d);
}

void onMicTap() {
  if (!serverOk) {
    uiCaption("Chưa nối được server AI. Kiểm tra địa chỉ server trong trang cấu hình.");
    return;
  }
  JsonDocument d;
  d["type"] = "mic";
  send(d);
}

void onNavSay(const std::string &text) {
  if (!serverOk) return;
  JsonDocument d;
  d["type"] = "say";
  d["text"] = text;
  send(d);
}

// Cho AI biết xe đang ở đâu trên tuyến để trả lời "còn bao xa".
void navLoop() {
  static uint32_t at = 0;
  if (!serverOk || millis() - at < 3000) return;
  at = millis();
  JsonDocument d;
  d["type"] = "nav";
  d["text"] = uiNavSummary();
  send(d);
}

// Vẽ xong một khung mới xin khung kế; camera tắt thì mỗi giây hỏi lại.
uint32_t camAskAt = 0;
void camLoop() {
  if (!serverOk || camLeft || !uiCamOpen() || (int32_t)(millis() - camAskAt) < 0) return;
  camAskAt = millis() + 100;  // server chỉ có 10 hình/giây
  camLeft = 3;
  JsonDocument d;
  d["type"] = "cam";
  send(d);
}

void onBinary(const uint8_t *payload, size_t len) {
  if (btRate()) btWriteSpeaker(payload, len);
  else if (camLeft) uiCamStrip(payload, len, 3 - camLeft--);
}

void onMessage(const uint8_t *payload, size_t len) {
  JsonDocument d;
  if (deserializeJson(d, payload, len)) return;
  String type = d["type"] | "";
  if (type == "voice") {
    String s = d["state"] | "idle";
    Voice v = s == "listening" ? Voice::LISTENING : s == "thinking" ? Voice::THINKING
              : s == "speaking" ? Voice::SPEAKING : Voice::IDLE;
    static Voice lastVoice = Voice::IDLE;
    if (v != lastVoice && v == Voice::LISTENING) beep(2200, 40);  // bắt đầu nghe
    if (v != lastVoice && v == Voice::THINKING) beep(1500, 25);   // đã nghe xong, đang nghĩ
    lastVoice = v;
    listening = v == Voice::LISTENING;
    btCapture(listening);
    setPeripheral(PIN_MIC_WS, listening);
    setPeripheral(PIN_SPK_SD, v == Voice::SPEAKING);
    if (v == Voice::LISTENING || v == Voice::IDLE) btFlushSpeaker();
    if (d["caption"].is<const char *>()) uiCaption(d["caption"].as<std::string>());
    uiVoice(v);
  } else if (type == "reply") {
    beep(2800, 20);  // có câu trả lời / lệnh từ server
    uiCaption(d["text"] | "");
    uiEmotion(d["emotion"] | "Normal");
    std::string action = d["action"] | "none";
    if (action == "open_map") uiShow(Screen::MAP);
    else if (action == "open_chat") uiShow(Screen::FACE);
    else uiAction(action);
  } else if (type == "cam_off") {
    camLeft = 0;
    camAskAt = millis() + 1000;
    uiCamMessage("Camera đang tắt, bật trên trang web");
  } else if (type == "adas") {
    setPeripheral(PIN_CAM_CS, (d["speed"] | 0) == 0);  // server gửi tốc độ 0 khi tắt camera
    static int lastLevel = 0;
    int level = d["level"] | 0;
    if (level > lastLevel) beep(level == 2 ? 3000 : 2000, level == 2 ? 300 : 120);  // chỉ kêu khi cảnh báo nặng lên
    lastLevel = level;
    uiAdas(d["speed"] | 0, level, d["alert"] | "");
  }
}

void onWs(WStype_t type, uint8_t *payload, size_t len) {
  switch (type) {
    case WStype_CONNECTED:
      serverOk = true;
      camLeft = 0;
      beep(2000, 40), beep(3000, 60);  // tiếng lên: đã nối server
      sendHello();
      break;
    case WStype_DISCONNECTED:
      if (serverOk) beep(800, 150);  // tiếng trầm: mất server (chỉ kêu một lần, không kêu mỗi lần thử lại)
      serverOk = listening = false;
      btCapture(false);
      setPeripheral(PIN_MIC_WS, false);
      setPeripheral(PIN_SPK_SD, false);
      setPeripheral(PIN_CAM_CS, true);
      uiVoice(Voice::IDLE);
      uiCamMessage("Chưa nối server AI");
      break;
    case WStype_TEXT: onMessage(payload, len); break;
    case WStype_BIN: onBinary(payload, len); break;
    default: break;
  }
}

uint32_t lastDiscover = 0;

// Ô server để trống: tìm máy quảng bá _robotai._tcp (server chạy --lan). Lệnh tra chặn vòng lặp tới 3 giây.
bool discoverServer(String &host, int &port) {
#if WOKWI
  return false;
#else
  lastDiscover = millis();
  int n = MDNS.queryService("robotai", "tcp");
  // kết quả chưa có bản ghi A/SRV trả về 0.0.0.0:0, bỏ qua để không nối nhầm
  for (int i = 0; i < n; i++) {
    if (MDNS.address(i) == IPAddress() || !MDNS.port(i)) continue;
    host = MDNS.address(i).toString();
    port = MDNS.port(i);
    Serial.printf("Tìm thấy server: %s:%d\n", host.c_str(), port);
    return true;
  }
  return false;
#endif
}

void connectServer() {
  int colon = config.server.indexOf(':');
  String host = colon < 0 ? config.server : config.server.substring(0, colon);
  int port = colon < 0 ? 8000 : config.server.substring(colon + 1).toInt();
  ws.disconnect();
  if (host.isEmpty() && !discoverServer(host, port)) return;
  ws.begin(host, port, "/ws/device");
}

void onConfigChanged() { connectServer(); }

void audioLoop() {
  static int lastRate = 0;
  if (btRate() != lastRate) {
    lastRate = btRate();
    if (serverOk) sendHello();
  }
  // Báo một lần mỗi lần nối loa; server đọc bằng Edge TTS. Loa nối trước server thì đợi có server mới báo.
  // Không dùng Bluetooth thì loa là trình duyệt, coi như "nối loa" khi nối được server.
  static bool announced = false;
  if (btSupported() ? !btRate() : !serverOk) announced = false;
  else if (serverOk && !announced) {
    announced = true;
    onNavSay(config.name.c_str() + std::string(" đã kết nối tới loa"));
  }
  static uint8_t buf[1024];
  if (!listening || !serverOk) return;
  size_t n = btReadMic(buf, sizeof buf);
  if (n) ws.sendBIN(buf, n);
}

// ---------- Wi-Fi ----------
void startSetupAp() {
  apMode = true;
  apPass = "00000000";  // mật khẩu cố định theo yêu cầu người dùng
  WiFi.mode(WIFI_AP_STA);  // cần STA để quét Wi-Fi xung quanh trên trang cấu hình
  WiFi.disconnect();  // thôi thử Wi-Fi cũ, không thì STA nhảy kênh làm rớt điện thoại đang vào Robot-Setup
  WiFi.softAP("Robot-Setup", apPass);
  dns.start(53, "*", WiFi.softAPIP());
  address = "Wi-Fi Robot-Setup, mật khẩu " + apPass;
  Serial.println(address);  // cho mạch chưa gắn màn hình
}

void wifiLoop() {
  static uint32_t startedAt = millis();
  if (apMode) {
    dns.processNextRequest();
    btLoop();
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    // chưa tìm thấy server tự động: 10 giây tìm lại một lần
    if (netReady && config.server.isEmpty() && !serverOk && millis() - lastDiscover > 10000) connectServer();
    if (netReady) return;
    netReady = true;
#if WOKWI
    address = "Cấu hình: http://localhost:8180";
#else
    MDNS.begin("robot");
    address = "Cấu hình: http://" + WiFi.localIP().toString();
#endif
    Serial.println(address);
    beep(2500, 60);  // đã vào Wi-Fi
    ws.onEvent(onWs);
    ws.setReconnectInterval(3000);
    ws.enableHeartbeat(15000, 5000, 2);
    connectServer();
    btBegin(config.name.c_str(), config.btAddr.c_str());
    Serial.printf("RAM trống: %u\n", (unsigned)ESP.getFreeHeap());
  } else if (!netReady && (config.ssid.isEmpty() || millis() - startedAt > 20000)) {
    startSetupAp();
  }
}

void setup() {
  Serial.begin(115200);
  configLoad();
#if WOKWI
  for (int pin : {PIN_MIC_WS, PIN_SPK_SD, PIN_CAM_CS}) pinMode(pin, OUTPUT);
  digitalWrite(PIN_CAM_CS, HIGH);
#else
  ledcAttach(PIN_BUZZER, 2000, 8);
  beep(1500, 80);  // bật máy, cũng để thử còi
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
#endif
  tft.init();
#if WOKWI
  // Đưa chiều quét về mặc định của chip để màn Wokwi đúng chiều, rồi xoay ngang.
  tft.startWrite();
  tft.writeCommand(0xB6);
  for (uint8_t v : {0x08, 0x82, 0x27}) tft.writeData(v);
  tft.endWrite();
  tft.setRotation(5);
#else
  tft.setRotation(4);  // màn đỏ 2,8" thật, chân cắm bên phải: chọn bằng màn thử trên mạch
#endif
#if WOKWI
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
#endif
  address = "Đang kết nối Wi-Fi...";
  uiBegin(tft);

#if NO_WIFI
  address = "Thử màn hình: Wi-Fi tắt";  // bản build robot-nowifi, chỉ để thử nguồn
#else
  WiFi.mode(WIFI_STA);
  if (config.ssid.length()) WiFi.begin(config.ssid.c_str(), config.pass.c_str(), WOKWI ? 6 : 0);
  configWebBegin();
#endif
}

void loop() {
#if !NO_WIFI
  wifiLoop();
  configWebLoop();
#endif
  if (netReady) {
    // Thư viện chỉ đọc một dòng header mỗi lần gọi và bỏ cuộc sau 1,5 giây. Màn bản đồ vẽ chậm nên phải gọi dồn khi đang nối.
    for (int i = 0; i == 0 || (i < 20 && !serverOk); i++) ws.loop();
    btLoop();
    audioLoop();
    navLoop();
    camLoop();
  }
  touchLoop();
#if !WOKWI
  joyLoop();
#endif
  uiStatus(address.c_str(), serverOk);
  uiLoop();
  delay(1);
}
