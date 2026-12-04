#include "bsp_mpu6050.h"
#include <math.h>

#define MPU6050_ADDR_LOW     (0x68U << 1)
#define MPU6050_ADDR_HIGH    (0x69U << 1)
#define MPU_REG_SMPLRT_DIV   0x19U
#define MPU_REG_CONFIG       0x1AU
#define MPU_REG_GYRO_CFG     0x1BU
#define MPU_REG_ACCEL_CFG    0x1CU
#define MPU_REG_ACCEL_XOUT_H 0x3BU
#define MPU_REG_PWR_MGMT_1   0x6BU
#define MPU_REG_WHO_AM_I     0x75U

#define RAD_TO_DEG           57.2957795f

static uint8_t s_mpu_ok = 0;
static uint8_t s_mpu_addr = MPU6050_ADDR_LOW;
static uint32_t s_retry_tick = 0;

static HAL_StatusTypeDef MPU_WriteReg(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t val)
{
    return HAL_I2C_Mem_Write(hi2c, s_mpu_addr, reg, I2C_MEMADD_SIZE_8BIT, &val, 1, 50);
}

uint8_t MPU6050_Init(I2C_HandleTypeDef *hi2c)
{
    uint8_t who = 0;
    s_mpu_addr = MPU6050_ADDR_LOW;
    if (HAL_I2C_Mem_Read(hi2c, s_mpu_addr, MPU_REG_WHO_AM_I, I2C_MEMADD_SIZE_8BIT, &who, 1, 50) != HAL_OK)
    {
        s_mpu_addr = MPU6050_ADDR_HIGH;
        if (HAL_I2C_Mem_Read(hi2c, s_mpu_addr, MPU_REG_WHO_AM_I, I2C_MEMADD_SIZE_8BIT, &who, 1, 50) != HAL_OK)
        {
            s_mpu_ok = 0;
            return 0;
        }
    }

    if (who == 0x00U || who == 0xFFU)
    {
        s_mpu_ok = 0;
        return 0;
    }

    MPU_WriteReg(hi2c, MPU_REG_PWR_MGMT_1, 0x00U); /* 解除休眠 */
    HAL_Delay(10);
    MPU_WriteReg(hi2c, MPU_REG_SMPLRT_DIV, 0x07U); /* 125Hz 采样 */
    MPU_WriteReg(hi2c, MPU_REG_CONFIG,     0x03U); /* 44Hz 低通滤波 */
    MPU_WriteReg(hi2c, MPU_REG_GYRO_CFG,   0x00U); /* +-250 dps */
    MPU_WriteReg(hi2c, MPU_REG_ACCEL_CFG,  0x00U); /* +-2 g */

    s_mpu_ok = 1;
    return 1;
}

void MPU6050_Update(I2C_HandleTypeDef *hi2c, MPU6050_Attitude_t *att, float dt_sec)
{
    uint8_t buf[14];
    if (!s_mpu_ok)
    {
        uint32_t now = HAL_GetTick();
        if ((now - s_retry_tick) >= 1000U)
        {
            s_retry_tick = now;
            MPU6050_Init(hi2c);
        }
        if (!s_mpu_ok)
        {
            att->online = 0;
            att->pitch = 0.0f;
            att->roll = 0.0f;
            att->accel_g = 1.0f;
            return;
        }
    }

    if (HAL_I2C_Mem_Read(hi2c, s_mpu_addr, MPU_REG_ACCEL_XOUT_H, I2C_MEMADD_SIZE_8BIT, buf, 14, 50) != HAL_OK)
    {
        att->online = 0;
        s_mpu_ok = 0;
        return;
    }

    int16_t ax_raw = (int16_t)((buf[0] << 8) | buf[1]);
    int16_t ay_raw = (int16_t)((buf[2] << 8) | buf[3]);
    int16_t az_raw = (int16_t)((buf[4] << 8) | buf[5]);
    int16_t gx_raw = (int16_t)((buf[8] << 8) | buf[9]);
    int16_t gy_raw = (int16_t)((buf[10] << 8) | buf[11]);

    float ax = (float)ax_raw / 16384.0f;
    float ay = (float)ay_raw / 16384.0f;
    float az = (float)az_raw / 16384.0f;
    float gx = (float)gx_raw / 131.0f;
    float gy = (float)gy_raw / 131.0f;

    float acc_roll  = atan2f(ay, sqrtf(ax * ax + az * az)) * RAD_TO_DEG;
    float acc_pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;

    /* 互补滤波融合加速度计与陀螺仪 */
    att->roll  = 0.96f * (att->roll  + gx * dt_sec) + 0.04f * acc_roll;
    att->pitch = 0.96f * (att->pitch + gy * dt_sec) + 0.04f * acc_pitch;
    att->accel_g = sqrtf(ax * ax + ay * ay + az * az);
    att->online = 1;
}
