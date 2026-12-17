// Giao diện trên màn cảm ứng 320x240. Không phụ thuộc mạng hay âm thanh.
#pragma once
#include <LovyanGFX.hpp>
#include <string>

enum class Screen { HOME, FACE, EMOTIONS, ACTIONS, MAP };
enum class Voice { IDLE, LISTENING, THINKING, SPEAKING };

void uiBegin(lgfx::LGFX_Device &display);
void uiLoop();
void uiTap(int x, int y);
void uiFocusNext();    // nút joystick: nhấn ngắn chuyển sang nút kế
void uiFocusSelect();  // nhấn giữ: bấm nút đang chọn
void uiShow(Screen s);
void uiVoice(Voice v);
void uiCaption(const std::string &text);
void uiStatus(const std::string &address, bool serverOk);
bool uiEmotion(const std::string &name);  // tên theo esp32-eyes, ví dụ "Happy"
bool uiAction(const std::string &name);   // blink, look_left, look_right, nod, shake, sleep
// level: 0 an toàn, 1 chú ý, 2 nguy hiểm
void uiAdas(int speed, int level, const std::string &alert);
std::string uiNavSummary();  // câu mô tả tình trạng dẫn đường, gửi kèm cho AI

// main.cpp cài đặt:
void onMicTap();
void onNavSay(const std::string &text);
