#include "bsp_keypad.h"

static const char KEY_MAP[4][4] = {
    {'D', 'C', 'B', 'A'},
    {'#', '9', '6', '3'},
    {'0', '8', '5', '2'},
    {'*', '7', '4', '1'}
};

static const uint16_t ROW_PINS[4] = {GPIO_PIN_0, GPIO_PIN_1, GPIO_PIN_2, GPIO_PIN_3};
static const uint16_t COL_PINS[4] = {GPIO_PIN_4, GPIO_PIN_5, GPIO_PIN_6, GPIO_PIN_7};

static char s_last_raw = 0;
static uint32_t s_debounce_tick = 0;
static uint8_t s_reported = 0;

static char Keypad_ReadRaw(void)
{
    char detected = 0;

    for (uint8_t r = 0; r < 4; r++)
    {
        /* 仅拉低当前扫描行 */
        for (uint8_t i = 0; i < 4; i++)
        {
            HAL_GPIO_WritePin(GPIOC, ROW_PINS[i], (i == r) ? GPIO_PIN_RESET : GPIO_PIN_SET);
        }
        /* 短暂稳定电平 */
        for (volatile uint8_t d = 0; d < 20; d++) { __NOP(); }

        for (uint8_t c = 0; c < 4; c++)
        {
            if (HAL_GPIO_ReadPin(GPIOC, COL_PINS[c]) == GPIO_PIN_RESET)
            {
                detected = KEY_MAP[r][c];
                break;
            }
        }
        if (detected != 0)
        {
            break;
        }
    }

    /* 恢复所有行高电平 */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3, GPIO_PIN_SET);
    return detected;
}

char Keypad_Scan(void)
{
    char raw = Keypad_ReadRaw();
    uint32_t now = HAL_GetTick();

    if (raw == 0)
    {
        s_last_raw = 0;
        s_reported = 0;
        return 0;
    }

    if (raw != s_last_raw)
    {
        s_last_raw = raw;
        s_debounce_tick = now;
        s_reported = 0;
        return 0;
    }

    if (!s_reported && (now - s_debounce_tick) >= 20U)
    {
        s_reported = 1;
        return raw;
    }
    return 0;
}
