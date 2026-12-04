#ifndef __BSP_LIGHT_H
#define __BSP_LIGHT_H

#include "main.h"

/* 光敏传感器 AO 引脚固定接在 PA0 (ADC1_IN5) */
void LightSensor_Init(void);
float LightSensor_ReadPct(void);

#endif /* __BSP_LIGHT_H */
