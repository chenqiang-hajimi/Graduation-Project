#ifndef TRANSMIT_LCD_FONT_H
#define TRANSMIT_LCD_FONT_H

#include <stdint.h>

#define LCD_FONT_WIDTH   8U
#define LCD_FONT_HEIGHT  16U

const uint8_t *LCD_Font_GetGlyph(char ch);

#endif /* TRANSMIT_LCD_FONT_H */
