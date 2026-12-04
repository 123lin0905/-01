#ifndef __BSP_OLED_H
#define __BSP_OLED_H

#include "main.h"

#define OLED_WIDTH   128
#define OLED_HEIGHT  64

void OLED_Init(I2C_HandleTypeDef *hi2c);
void OLED_Clear(void);
void OLED_Refresh(I2C_HandleTypeDef *hi2c);

void OLED_DrawPixel(uint8_t x, uint8_t y, uint8_t on);
void OLED_DrawLine(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t on);
void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on);
void OLED_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on);

void OLED_ShowChar6x8(uint8_t x, uint8_t y, char ch);
void OLED_ShowString6x8(uint8_t x, uint8_t y, const char *str);
void OLED_ShowString8x16(uint8_t x, uint8_t y, const char *str);
void OLED_DrawBitmap(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *bmp);

extern const uint8_t BMP_AGRI_LOGO_32x32[128];

#endif /* __BSP_OLED_H */
