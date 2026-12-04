#ifndef __BSP_MPU6050_H
#define __BSP_MPU6050_H

#include "main.h"

typedef struct
{
    float pitch;
    float roll;
    float accel_g;
    uint8_t online;
} MPU6050_Attitude_t;

uint8_t MPU6050_Init(I2C_HandleTypeDef *hi2c);
void MPU6050_Update(I2C_HandleTypeDef *hi2c, MPU6050_Attitude_t *att, float dt_sec);

#endif /* __BSP_MPU6050_H */
