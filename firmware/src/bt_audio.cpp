#include "bt_audio.h"

#if USE_BT
#include <Arduino.h>
#include <string>
#include <vector>
#include "esp32-hal-bt-mem.h"
#include "esp32-hal-bt.h"
#include "esp_bt_device.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#include "esp_hf_ag_api.h"
#include "esp_timer.h"
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"

#if !CONFIG_BT_HFP_AUDIO_DATA_PATH_HCI
#error "Arduino core này đẩy tiếng HFP ra chân PCM. Dùng platform trong platformio.ini (core >= 3.3.8)."
#endif

namespace {
struct Device { std::string addr, name; };
std::vector<Device> found;
SemaphoreHandle_t foundLock;

esp_bd_addr_t peer;
bool havePeer = false;
volatile bool ready = false, scanning = false, linked = false, capture = false, flush = false;
volatile int rate = 0;
uint32_t linkTryAt = 0, audioTryAt = 0;

constexpr size_t SPK_BYTES = 12 * 1024, MIC_BYTES = 8 * 1024;
StreamBufferHandle_t spk, mic;
esp_timer_handle_t pullTimer;

bool parse(const char *s, uint8_t *out) {
  unsigned v[6];
  if (sscanf(s, "%2x:%2x:%2x:%2x:%2x:%2x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) out[i] = v[i];
  return true;
}

void onFound(const esp_bt_gap_cb_param_t::disc_res_param &r) {
  std::string name;
  uint32_t cod = 0;
  for (int i = 0; i < r.num_prop; i++) {
    const auto &p = r.prop[i];
    if (p.type == ESP_BT_GAP_DEV_PROP_COD) cod = *(uint32_t *)p.val;
    if (p.type == ESP_BT_GAP_DEV_PROP_BDNAME) name.assign((char *)p.val, p.len);
    if (p.type == ESP_BT_GAP_DEV_PROP_EIR && name.empty()) {
      uint8_t len = 0;
      uint8_t *n = esp_bt_gap_resolve_eir_data((uint8_t *)p.val, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &len);
      if (n) name.assign((char *)n, len);
    }
  }
  if (esp_bt_gap_get_cod_major_dev(cod) != ESP_BT_COD_MAJOR_DEV_AV) return;  // chỉ lấy thiết bị âm thanh
  name = name.c_str();  // bỏ byte 0 thừa ở cuối
  char addr[18];
  snprintf(addr, sizeof addr, "%02x:%02x:%02x:%02x:%02x:%02x", r.bda[0], r.bda[1], r.bda[2], r.bda[3], r.bda[4], r.bda[5]);
  xSemaphoreTake(foundLock, portMAX_DELAY);
  bool known = false;
  for (auto &d : found)
    if (d.addr == addr) {
      known = true;
      if (!name.empty()) d.name = name;
    }
  if (!known) found.push_back({addr, name});
  xSemaphoreGive(foundLock);
}

void onGap(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *p) {
  if (event == ESP_BT_GAP_DISC_RES_EVT) {
    onFound(p->disc_res);
  } else if (event == ESP_BT_GAP_DISC_STATE_CHANGED_EVT) {
    scanning = p->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STARTED;
  } else if (event == ESP_BT_GAP_CFM_REQ_EVT) {
    esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, true);
  } else if (event == ESP_BT_GAP_PIN_REQ_EVT) {
    esp_bt_pin_code_t pin = {'0', '0', '0', '0'};  // tai nghe đời cũ dùng mã 0000
    esp_bt_gap_pin_reply(p->pin_req.bda, true, 4, pin);
  } else if (event == ESP_BT_GAP_AUTH_CMPL_EVT) {
    Serial.printf("[bt] ghép đôi: %s\n", p->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS ? "xong" : "lỗi");
  }
}

// Ngăn xếp Bluetooth gọi lại liên tục tới khi trả về 0.
uint32_t onPull(uint8_t *buf, uint32_t len) {
  if (flush) {
    uint8_t trash[64];
    while (xStreamBufferReceive(spk, trash, sizeof trash, 0)) {}
    flush = false;
  }
  if (xStreamBufferBytesAvailable(spk) < len) return 0;
  return xStreamBufferReceive(spk, buf, len, 0);
}

void onMic(const uint8_t *buf, uint32_t len) {
  if (capture) xStreamBufferSend(mic, buf, len, 0);
}

void onHfp(esp_hf_cb_event_t event, esp_hf_cb_param_t *p) {
  switch (event) {
    case ESP_HF_PROF_STATE_EVT:
      ready = p->prof_stat.state == ESP_HF_INIT_SUCCESS;
      break;
    case ESP_HF_CONNECTION_STATE_EVT:
      Serial.printf("[bt] kết nối: %d\n", p->conn_stat.state);
      linked = p->conn_stat.state == ESP_HF_CONNECTION_STATE_SLC_CONNECTED;
      if (!linked) rate = 0;
      break;
    case ESP_HF_AUDIO_STATE_EVT: {
      auto s = p->audio_stat.state;
      rate = s == ESP_HF_AUDIO_STATE_CONNECTED_MSBC ? 16000 : s == ESP_HF_AUDIO_STATE_CONNECTED ? 8000 : 0;
      esp_timer_stop(pullTimer);
      if (rate) esp_timer_start_periodic(pullTimer, rate == 16000 ? 7500 : 3750);
      Serial.printf("[bt] kênh tiếng: %d Hz\n", (int)rate);
      break;
    }
    // Tai nghe hỏi trạng thái "điện thoại", phải trả lời thì mới kết nối xong.
    case ESP_HF_CIND_RESPONSE_EVT:
      esp_hf_ag_cind_response(p->cind_rep.remote_addr, ESP_HF_CALL_STATUS_NO_CALLS, ESP_HF_CALL_SETUP_STATUS_IDLE,
                              ESP_HF_NETWORK_STATE_AVAILABLE, 4, ESP_HF_ROAMING_STATUS_INACTIVE, 3,
                              ESP_HF_CALL_HELD_STATUS_NONE);
      break;
    case ESP_HF_COPS_RESPONSE_EVT: {
      char op[] = "Robot";
      esp_hf_ag_cops_response(p->cops_rep.remote_addr, op);
      break;
    }
    case ESP_HF_UNAT_RESPONSE_EVT:
      esp_hf_ag_unknown_at_send(p->unat_rep.remote_addr, nullptr);
      break;
    default:
      break;
  }
}
}  // namespace

bool btSupported() { return true; }

void btBegin(const char *deviceName, const char *addr) {
  foundLock = xSemaphoreCreateMutex();
  esp_bluedroid_config_t cfg = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
  // Bật Bluetooth trước rồi mới tạo bộ đệm: ngăn xếp BT cần khối RAM liền lớn hơn.
  bool ok = btStartMode(BT_MODE_CLASSIC_BT) && esp_bluedroid_init_with_cfg(&cfg) == ESP_OK && esp_bluedroid_enable() == ESP_OK;
  if (ok) {
    spk = xStreamBufferCreate(SPK_BYTES, 1);
    mic = xStreamBufferCreate(MIC_BYTES, 1);
  }
  if (!ok || !spk || !mic) {
    Serial.printf("[bt] không bật được Bluetooth, RAM trống %u\n", (unsigned)ESP.getFreeHeap());
    return;
  }
  esp_timer_create_args_t t = {};
  t.callback = [](void *) { esp_hf_ag_outgoing_data_ready(); };
  t.name = "hfp";
  esp_timer_create(&t, &pullTimer);
  esp_bt_gap_set_device_name(deviceName);
  esp_bt_gap_register_callback(onGap);
  esp_bt_io_cap_t io = ESP_BT_IO_CAP_NONE;
  esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &io, sizeof io);
  esp_hf_ag_register_callback(onHfp);
  esp_hf_ag_init();
  esp_hf_ag_register_data_callback(onMic, onPull);
  esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
  havePeer = parse(addr, peer);
}

void btLoop() {
  if (!ready || !havePeer || scanning) return;
  uint32_t now = millis();
  if (!linked && now - linkTryAt > 10000) {
    linkTryAt = now;
    esp_hf_ag_slc_connect(peer);
  } else if (linked && !rate && now - audioTryAt > 4000) {
    audioTryAt = now;
    esp_hf_ag_audio_connect(peer);
  }
}

void btScan() {
  if (!ready || scanning) return;
  xSemaphoreTake(foundLock, portMAX_DELAY);
  found.clear();
  xSemaphoreGive(foundLock);
  scanning = esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 8, 0) == ESP_OK;  // khoảng 10 giây
}
bool btScanning() { return scanning; }

void btDevices(const std::function<void(const char *, const char *)> &each) {
  if (!foundLock) return;
  xSemaphoreTake(foundLock, portMAX_DELAY);
  for (auto &d : found) each(d.addr.c_str(), d.name.c_str());
  xSemaphoreGive(foundLock);
}

void btConnect(const char *addr) {
  if (linked) esp_hf_ag_slc_disconnect(peer);
  if (scanning) esp_bt_gap_cancel_discovery();
  havePeer = parse(addr, peer);
  linkTryAt = millis() - 9000;  // chờ 1 giây cho kết nối cũ đóng hẳn
}

const char *btState() { return linked ? "connected" : havePeer ? "connecting" : "off"; }
int btRate() { return rate; }
void btCapture(bool on) {
  if (on && !capture) {
    uint8_t trash[64];
    while (xStreamBufferReceive(mic, trash, sizeof trash, 0)) {}
  }
  capture = on;
}
size_t btReadMic(uint8_t *buf, size_t max) { return mic ? xStreamBufferReceive(mic, buf, max, 0) : 0; }
void btWriteSpeaker(const uint8_t *buf, size_t len) {
  if (rate) xStreamBufferSend(spk, buf, len, 0);
}
void btFlushSpeaker() { flush = true; }

#else
bool btSupported() { return false; }
void btBegin(const char *, const char *) {}
void btLoop() {}
void btScan() {}
bool btScanning() { return false; }
void btDevices(const std::function<void(const char *, const char *)> &) {}
void btConnect(const char *) {}
const char *btState() { return "off"; }
int btRate() { return 0; }
void btCapture(bool) {}
size_t btReadMic(uint8_t *, size_t) { return 0; }
void btWriteSpeaker(const uint8_t *, size_t) {}
void btFlushSpeaker() {}
#endif
