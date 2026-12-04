#include "bsp_light.h"

void LightSensor_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_ADC_CLK_ENABLE();

    /* 配置 PA0 为模拟输入并打开模拟开关 (ADC1_IN5) */
    GPIO_InitStruct.Pin = GPIO_PIN_0;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG_ADC_CONTROL;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* 选择同步时钟 HCLK/2 (40MHz) */
    ADC1_COMMON->CCR = (ADC1_COMMON->CCR & ~ADC_CCR_CKMODE_Msk) | ADC_CCR_CKMODE_1;

    /* 退出深度掉电并开启 ADC 内部稳压器 */
    ADC1->CR &= ~ADC_CR_DEEPPWD;
    ADC1->CR |= ADC_CR_ADVREGEN;
    HAL_Delay(2);

    /* 单端校准 */
    ADC1->CR &= ~ADC_CR_ADCALDIF;
    ADC1->CR |= ADC_CR_ADCAL;
    while (ADC1->CR & ADC_CR_ADCAL)
    {
    }

    /* 使能 ADC1 */
    ADC1->ISR = ADC_ISR_ADRDY;
    ADC1->CR |= ADC_CR_ADEN;
    while (!(ADC1->ISR & ADC_ISR_ADRDY))
    {
    }
}

static uint16_t LightSensor_ReadRawOnce(void)
{
    /* 通道 5 (PA0)，采样时间 47.5 周期 */
    ADC1->SMPR1 = (ADC1->SMPR1 & ~ADC_SMPR1_SMP5_Msk) | (4U << ADC_SMPR1_SMP5_Pos);
    ADC1->SQR1 = (5U << ADC_SQR1_SQ1_Pos); /* L=0 (1个转换), SQ1=CH5 */

    ADC1->ISR = ADC_ISR_EOC;
    ADC1->CR |= ADC_CR_ADSTART;
    uint32_t timeout = 50000U;
    while (!(ADC1->ISR & ADC_ISR_EOC))
    {
        if (--timeout == 0U) return 2048U;
    }
    return (uint16_t)(ADC1->DR & 0x0FFFU);
}

float LightSensor_ReadPct(void)
{
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 5; i++)
    {
        sum += LightSensor_ReadRawOnce();
    }
    float avg = (float)sum / 5.0f;

    /* 常见 4 脚光敏模块：光越强 AO 电压越低，越暗电压越高 */
    float pct = (1.0f - (avg / 4095.0f)) * 100.0f;
    if (pct < 0.0f)   pct = 0.0f;
    if (pct > 100.0f) pct = 100.0f;
    return pct;
}
