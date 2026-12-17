// Mic + loa Bluetooth qua HFP (kiểu cuộc gọi thoại). ESP32 đóng vai điện thoại, tai nghe/loa là thiết bị ngoài.
// Chỉ chạy trên ESP32 đời đầu (WROOM/WROVER). ESP32-S3/C3 và Wokwi không có Bluetooth Classic.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <functional>

bool btSupported();
void btBegin(const char *deviceName, const char *addr);
void btLoop();
void btScan();
bool btScanning();
void btDevices(const std::function<void(const char *addr, const char *name)> &each);
void btConnect(const char *addr);  // "" = quên thiết bị
const char *btState();             // "off", "connecting", "connected"
int btRate();                      // 0 khi chưa có kênh tiếng, còn lại 8000 hoặc 16000 Hz
void btCapture(bool on);
size_t btReadMic(uint8_t *buf, size_t max);       // PCM 16 bit mono
void btWriteSpeaker(const uint8_t *buf, size_t len);
void btFlushSpeaker();
