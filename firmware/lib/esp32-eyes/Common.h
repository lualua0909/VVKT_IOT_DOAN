#ifndef COMMON_h
#define COMMON_h

#include <LovyanGFX.hpp>

// Khung vẽ 1 bit của đôi mắt. Chương trình chính tạo sprite này rồi tự đẩy ra màn hình.
extern LGFX_Sprite eyeCanvas;

// Các biểu cảm gốc thiết kế cho OLED 128x64, phóng to cho màn 320x240.
constexpr float EYE_SCALE = 2.4f;

#endif
