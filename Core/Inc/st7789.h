#ifndef TRANSMIT_ST7789_H
#define TRANSMIT_ST7789_H

#include "main.h"
#include <stdint.h>

/* 屏幕方向选择：
 * 0: 竖屏 240x320 (0°)
 * 1: 横屏 320x240 (90°，默认，排线在右侧/左侧)
 * 2: 竖屏 240x320 (180°)
 * 3: 横屏 320x240 (270°，若画面倒置可改为 3)
 */
#define ST7789_ROTATION     1

#if (ST7789_ROTATION == 0) || (ST7789_ROTATION == 2)
  #define ST7789_WIDTH      240U
  #define ST7789_HEIGHT     320U
#else
  #define ST7789_WIDTH      320U
  #define ST7789_HEIGHT     240U
#endif

/* 常用 RGB565 颜色宏 */
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8U) << 8) | (((g) & 0xFCU) << 3) | ((b) >> 3)))

#define COLOR_BLACK         0x0000U
#define COLOR_WHITE         0xFFFFU
#define COLOR_RED           0xF800U
#define COLOR_GREEN         0x07E0U
#define COLOR_BLUE          0x001FU
#define COLOR_YELLOW        0xFFE0U
#define COLOR_CYAN          0x07FFU

void ST7789_Init(void);
void ST7789_Backlight(uint8_t on);
void ST7789_FillScreen(uint16_t color);
void ST7789_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void ST7789_DrawPixel(uint16_t x, uint16_t y, uint16_t color);
void ST7789_DrawHLine(uint16_t x, uint16_t y, uint16_t w, uint16_t color);
void ST7789_DrawVLine(uint16_t x, uint16_t y, uint16_t h, uint16_t color);
void ST7789_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void ST7789_FillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color);
void ST7789_DrawChar(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg, uint8_t scale);
void ST7789_DrawString(uint16_t x, uint16_t y, const char *str, uint16_t fg, uint16_t bg, uint8_t scale);

#endif /* TRANSMIT_ST7789_H */
