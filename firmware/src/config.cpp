#include "config.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include "camera.h"
#include "bt_audio.h"
#include "config_page.h"

Config config;

namespace {
WebServer web(80);
uint32_t restartAt = 0;

#if WOKWI
constexpr const char *DEFAULT_SSID = "Wokwi-GUEST", *DEFAULT_SERVER = "host.wokwi.internal:8000";
#else
constexpr const char *DEFAULT_SSID = "", *DEFAULT_SERVER = "";
#endif

void reply(int code, const JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  web.sendHeader("Cache-Control", "no-store");
  web.send(code, "application/json", out);
}

void fail(const char *message) {
  JsonDocument doc;
  doc["error"] = message;
  reply(400, doc);
}

// Bắt buộc JSON: trang web lạ không gửi được kiểu này tới robot vì trình duyệt sẽ chặn.
bool readJson(JsonDocument &doc) {
  if (web.header("Content-Type").startsWith("application/json") && !deserializeJson(doc, web.arg("plain"))) return true;
  fail("Dữ liệu không hợp lệ");
  return false;
}

void getConfig() {
  JsonDocument d;
  d["ssid"] = config.ssid;
  d["server"] = config.server;
  d["model"] = config.model;
  d["name"] = config.name;
  d["voice"] = config.voice;
  d["touchFlip"] = config.touchFlip;
  d["keyTail"] = config.apiKey.length() > 8 ? config.apiKey.substring(config.apiKey.length() - 4) : "";
  d["hasPass"] = !config.pass.isEmpty();
  d["heap"] = ESP.getFreeHeap();
  reply(200, d);
}

void postConfig() {
  JsonDocument d;
  if (!readJson(d)) return;
  String ssid = d["ssid"] | "", pass = d["pass"] | "", server = d["server"] | "", key = d["apiKey"] | "",
         model = d["model"] | "", name = d["name"] | "", voice = d["voice"] | "";
  ssid.trim(); server.trim(); key.trim(); name.trim();
  if (ssid.isEmpty() || ssid.length() > 32) return fail("Tên Wi-Fi phải có 1 đến 32 ký tự");
  if (pass.length() && (pass.length() < 8 || pass.length() > 63)) return fail("Mật khẩu Wi-Fi phải có 8 đến 63 ký tự");
  if (server.isEmpty() || server.length() > 80 || server.indexOf('/') >= 0 || server.indexOf(' ') >= 0)
    return fail("Server phải có dạng 192.168.1.10:8000");
  if (key.length() > 200 || name.isEmpty() || name.length() > 30 || model.length() > 60 || voice.length() > 60)
    return fail("Có ô bị bỏ trống hoặc quá dài");

  bool wifiChanged = ssid != config.ssid || pass.length() || (d["openWifi"] | false);
  // Đổi server mà không nhập lại key thì xoá key cũ, để người khác không lừa robot gửi key sang máy họ.
  if (key.length()) config.apiKey = key;
  else if (server != config.server || (d["clearKey"] | false)) config.apiKey = "";
  if (pass.length()) config.pass = pass;
  else if (ssid != config.ssid || (d["openWifi"] | false)) config.pass = "";
  config.ssid = ssid;
  config.server = server;
  config.model = model;
  config.name = name;
  config.voice = voice;
  config.touchFlip = (d["touchFlip"] | 0) & 3;
  configSave();

  JsonDocument r;
  r["restart"] = wifiChanged;
  reply(200, r);
  if (wifiChanged) restartAt = millis() + 800;
  else onConfigChanged();
}

void getBt() {
  JsonDocument d;
  d["supported"] = btSupported();
  d["state"] = btState();
  d["scanning"] = btScanning();
  d["saved"] = config.btName;
  JsonArray list = d["devices"].to<JsonArray>();
  btDevices([&](const char *addr, const char *name) {
    JsonObject o = list.add<JsonObject>();
    o["addr"] = addr;
    o["name"] = name;
  });
  reply(200, d);
}

void postBt() {
  JsonDocument d;
  if (!readJson(d)) return;
  String action = d["action"] | "", addr = d["addr"] | "";
  if (!btSupported()) return fail("Bản này không dùng Bluetooth");
  if (action == "scan") {
    btScan();
  } else if (action == "connect" || action == "forget") {
    if (action == "connect" && addr.length() != 17) return fail("Địa chỉ Bluetooth không hợp lệ");
    config.btAddr = action == "connect" ? addr : "";
    config.btName = action == "connect" ? String(d["name"] | "").substring(0, 40) : "";
    configSave();
    btConnect(config.btAddr.c_str());
  } else {
    return fail("Lệnh không hợp lệ");
  }
  getBt();
}
// Quét chạy nền vì quét đồng bộ làm treo web server vài giây.
void getWifi() {
  JsonDocument d;
  int n = WiFi.scanComplete();
  d["scanning"] = n == WIFI_SCAN_RUNNING;
  JsonArray list = d["networks"].to<JsonArray>();
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i).isEmpty()) continue;
    JsonObject o = list.add<JsonObject>();
    o["ssid"] = WiFi.SSID(i);
    o["rssi"] = WiFi.RSSI(i);
    o["open"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
  }
  reply(200, d);
}

void postWifi() {
  JsonDocument d;
  if (!readJson(d)) return;
  if (WiFi.scanComplete() != WIFI_SCAN_RUNNING) {
    WiFi.scanDelete();
    WiFi.scanNetworks(true);
  }
  getWifi();
}
}  // namespace

void configLoad() {
  Preferences p;
  p.begin("robot", false);
  config.ssid = p.getString("ssid", DEFAULT_SSID);
  config.pass = p.getString("pass", "");
  config.server = p.getString("server", DEFAULT_SERVER);
  config.apiKey = p.getString("key", "");
  config.model = p.getString("model", "meta/muse-ember-1.1:free");
  config.name = p.getString("name", "Robo");
  config.voice = p.getString("voice", "vi-VN-HoaiMyNeural");
  config.btAddr = p.getString("btaddr", "");
  config.btName = p.getString("btname", "");
  config.touchFlip = p.getUChar("touch", 0);
  p.end();
}

void configSave() {
  Preferences p;
  p.begin("robot", false);
  p.putString("ssid", config.ssid);
  p.putString("pass", config.pass);
  p.putString("server", config.server);
  p.putString("key", config.apiKey);
  p.putString("model", config.model);
  p.putString("name", config.name);
  p.putString("voice", config.voice);
  p.putString("btaddr", config.btAddr);
  p.putString("btname", config.btName);
  p.putUChar("touch", config.touchFlip);
  p.end();
}

void configWebBegin() {
  web.collectAllHeaders();
  web.on("/", HTTP_GET, [] { web.send_P(200, "text/html; charset=utf-8", CONFIG_PAGE); });
  web.on("/api/config", HTTP_GET, getConfig);
  web.on("/api/config", HTTP_POST, postConfig);
  web.on("/api/wifi", HTTP_GET, getWifi);
  web.on("/api/wifi", HTTP_POST, postWifi);
  web.on("/api/bt", HTTP_GET, getBt);
  web.on("/api/bt", HTTP_POST, postBt);
  camRoutes(web);
  // Điện thoại vào Wi-Fi của robot sẽ tự bật trang này (captive portal).
  web.onNotFound([] {
    web.sendHeader("Location", "/");
    web.send(302);
  });
  web.begin();
}

void configWebLoop() {
  web.handleClient();
  if (restartAt && millis() > restartAt) ESP.restart();
}
