#ifndef __BSP_LCD_H
#define __BSP_LCD_H

#include "main.h"

/* 横屏 160x128 (ST7735 1.8寸标准分辨率；若是 0.96寸 80x160 可改此处宏) */
#define LCD_WIDTH   160
#define LCD_HEIGHT  128
#define LCD_X_OFF   0
#define LCD_Y_OFF   0

/* 常用 RGB565 颜色 */
#define COLOR_BLACK    0x0000U
#define COLOR_WHITE    0xFFFFU
#define COLOR_RED      0xF800U
#define COLOR_GREEN    0x07E0U
#define COLOR_BLUE     0x001FU
#define COLOR_CYAN     0x07FFU
#define COLOR_YELLOW   0xFFE0U
#define COLOR_ORANGE   0xFD20U
#define COLOR_DARKGRAY 0x2104U
#define COLOR_NAVY     0x000FU
#define COLOR_DARKGRN  0x0320U

void LCD_Init(SPI_HandleTypeDef *hspi);
void LCD_FillScreen(uint16_t color);
void LCD_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void LCD_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void LCD_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);

void LCD_ShowString(uint16_t x, uint16_t y, const char *str, uint16_t fg, uint16_t bg, uint8_t scale);
void LCD_DrawBitmapScaled(uint16_t x, uint16_t y, uint8_t w, uint8_t h, const uint8_t *bmp,
                          uint16_t fg, uint16_t bg, uint8_t scale);

extern const uint8_t BMP_AGRI_LOGO_32x32[128];
extern const uint8_t BMP_THIEF_F1_24x24[72];
extern const uint8_t BMP_THIEF_F2_24x24[72];

#endif /* __BSP_LCD_H */
