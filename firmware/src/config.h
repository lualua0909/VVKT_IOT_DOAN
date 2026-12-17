// Cấu hình lưu trong flash (NVS) và trang web cấu hình chạy trên ESP32.
#pragma once
#include <Arduino.h>

struct Config {
  String ssid, pass;
  String server;   // "host:port" của server AI
  String apiKey;   // để trống = dùng key của server
  String model, name, voice;
  String btAddr, btName;
  uint8_t touchFlip = 0;  // bit 0: lật ngang, bit 1: lật dọc
};
extern Config config;

void configLoad();
void configSave();
void configWebBegin();
void configWebLoop();

// main.cpp cài đặt, được gọi sau khi người dùng bấm Lưu
void onConfigChanged();
