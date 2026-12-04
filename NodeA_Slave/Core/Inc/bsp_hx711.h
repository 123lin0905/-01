#ifndef __BSP_HX711_H
#define __BSP_HX711_H

#include "main.h"

/* 称重传感器比例系数，可根据实际砝码微调（常见 5kg 传感器约为 420~450） */
#define HX711_SCALE_FACTOR  430.0f

void HX711_Init(void);
void HX711_Tare(uint8_t samples);
float HX711_GetWeightGrams(void);
uint8_t HX711_IsOnline(void);

#endif /* __BSP_HX711_H */
