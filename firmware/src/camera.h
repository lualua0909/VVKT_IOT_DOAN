// Camera OV7670 (không FIFO) trên mạch thật: trang /camera xem ảnh, /cam.bmp lấy một khung hình.
#pragma once
#include <WebServer.h>

void camRoutes(WebServer &web);
