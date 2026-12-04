#include "bsp_hx711.h"
#include <math.h>

static int32_t s_tare_offset = 0;
static uint8_t s_hx711_online = 0;
static float s_weight_buf[5] = {0};
static uint8_t s_buf_idx = 0;

static void DWT_DelayInit(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static void DWT_DelayUs(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (HAL_RCC_GetHCLKFreq() / 1000000U);
    while ((DWT->CYCCNT - start) < ticks)
    {
    }
}

static int32_t HX711_ReadRaw(void)
{
    uint32_t count = 0;
    uint32_t timeout = 0;

    HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_RESET);
    DWT_DelayUs(1);

    /* 等待 DT 变低，带超时保护防止未接模块时死机 */
    while (HAL_GPIO_ReadPin(HX711_DT_GPIO_Port, HX711_DT_Pin) == GPIO_PIN_SET)
    {
        DWT_DelayUs(10);
        if (++timeout > 15000U) /* ~150ms */
        {
            s_hx711_online = 0;
            return s_tare_offset;
        }
    }

    s_hx711_online = 1;
    __disable_irq();
    for (uint8_t i = 0; i < 24; i++)
    {
        HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_SET);
        DWT_DelayUs(1);
        count <<= 1;
        HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_RESET);
        DWT_DelayUs(1);
        if (HAL_GPIO_ReadPin(HX711_DT_GPIO_Port, HX711_DT_Pin) == GPIO_PIN_SET)
        {
            count++;
        }
    }

    /* 第 25 个脉冲选择通道 A，增益 128 */
    HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_SET);
    DWT_DelayUs(1);
    HAL_GPIO_WritePin(HX711_SCK_GPIO_Port, HX711_SCK_Pin, GPIO_PIN_RESET);
    DWT_DelayUs(1);
    __enable_irq();

    /* 24 位有符号数符号扩展 */
    if (count & 0x800000U)
    {
        count |= 0xFF000000U;
    }
    return (int32_t)count;
}

void HX711_Init(void)
{
    DWT_DelayInit();
    HAL_Delay(250); /* 等待 HX711 上电稳压 */
    for (uint8_t i = 0; i < 3; i++)
    {
        (void)HX711_ReadRaw();
        HAL_Delay(30);
    }
    HX711_Tare(10);
}

void HX711_Tare(uint8_t samples)
{
    int64_t sum = 0;
    uint8_t valid_cnt = 0;
    if (samples == 0) samples = 1;

    for (uint8_t i = 0; i < samples; i++)
    {
        int32_t raw = HX711_ReadRaw();
        if (s_hx711_online)
        {
            sum += raw;
            valid_cnt++;
        }
        HAL_Delay(25);
    }
    if (valid_cnt > 0)
    {
        s_tare_offset = (int32_t)(sum / valid_cnt);
    }

    for (uint8_t i = 0; i < 5; i++)
    {
        s_weight_buf[i] = 0.0f;
    }
}

float HX711_GetWeightGrams(void)
{
    int32_t raw = HX711_ReadRaw();
    if (!s_hx711_online)
    {
        return 0.0f;
    }

    float g = (float)(raw - s_tare_offset) / HX711_SCALE_FACTOR;
    /* 零点死区：空载微小漂移直接归零，支持最大 5KG (5000g) */
    if (fabsf(g) < 3.0f || g < 0.0f)
    {
        g = 0.0f;
    }
    if (g > 5000.0f)
    {
        g = 5000.0f;
    }

    /* 5 点滑动平均滤波 */
    s_weight_buf[s_buf_idx] = g;
    s_buf_idx = (s_buf_idx + 1U) % 5U;

    float sum = 0.0f;
    for (uint8_t i = 0; i < 5; i++)
    {
        sum += s_weight_buf[i];
    }
    return sum / 5.0f;
}

uint8_t HX711_IsOnline(void)
{
    return s_hx711_online;
}
