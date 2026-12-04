#include "slave_protocol.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define RX_BUF_SIZE 96

static UART_HandleTypeDef *s_uart = NULL;
static uint8_t s_rx_byte = 0;
static char s_rx_buf[RX_BUF_SIZE];
static uint8_t s_rx_idx = 0;
static volatile uint8_t s_line_ready = 0;
static char s_line_copy[RX_BUF_SIZE];

static uint8_t CalcXorChecksum(const char *str, size_t len)
{
    uint8_t crc = 0;
    for (size_t i = 0; i < len; i++)
    {
        crc ^= (uint8_t)str[i];
    }
    return crc;
}

void SlaveProto_Init(UART_HandleTypeDef *huart)
{
    s_uart = huart;
    s_rx_idx = 0;
    s_line_ready = 0;
    HAL_UART_Receive_IT(s_uart, &s_rx_byte, 1);
}

void SlaveProto_RxByteCallback(UART_HandleTypeDef *huart)
{
    if (s_uart == NULL || huart->Instance != s_uart->Instance)
    {
        return;
    }

    if (s_rx_byte == '\n' || s_rx_byte == '\r')
    {
        if (s_rx_idx > 0 && !s_line_ready)
        {
            s_rx_buf[s_rx_idx] = '\0';
            strncpy(s_line_copy, s_rx_buf, RX_BUF_SIZE - 1);
            s_line_copy[RX_BUF_SIZE - 1] = '\0';
            s_line_ready = 1;
        }
        s_rx_idx = 0;
    }
    else if (s_rx_idx < (RX_BUF_SIZE - 1))
    {
        s_rx_buf[s_rx_idx++] = (char)s_rx_byte;
    }
    else
    {
        s_rx_idx = 0;
    }

    HAL_UART_Receive_IT(s_uart, &s_rx_byte, 1);
}

void SlaveProto_Process(Slave_CtrlState_t *ctrl)
{
    if (!s_line_ready)
    {
        return;
    }

    char line[RX_BUF_SIZE];
    strncpy(line, s_line_copy, RX_BUF_SIZE - 1);
    line[RX_BUF_SIZE - 1] = '\0';
    s_line_ready = 0;

    if (strncmp(line, "$CMD,", 5) != 0)
    {
        return;
    }

    char *star = strchr(line, '*');
    if (star != NULL)
    {
        uint8_t expected = CalcXorChecksum(line + 1, (size_t)(star - (line + 1)));
        uint8_t got = (uint8_t)strtoul(star + 1, NULL, 16);
        if (expected != got)
        {
            return;
        }
        *star = '\0';
    }

    char cmd[16] = {0};
    float arg = 0.0f;
    if (sscanf(line + 5, "%15[^,],%f", cmd, &arg) >= 1)
    {
        if (strcmp(cmd, "TARE") == 0)
        {
            ctrl->tare_req = 1;
        }
        else if (strcmp(cmd, "ALARM") == 0)
        {
            int mode = (int)arg;
            if (mode >= 0 && mode <= 2)
            {
                ctrl->alarm_mode = (Slave_AlarmMode_t)mode;
            }
        }
        else if (strcmp(cmd, "LIMIT") == 0)
        {
            if (arg >= 5.0f && arg <= 95.0f)
            {
                ctrl->light_limit_pct = arg;
            }
        }
    }
}

void SlaveProto_SendTelemetry(UART_HandleTypeDef *huart,
                              float weight_g,
                              float light_pct,
                              uint8_t pir_state,
                              uint8_t alarm_state)
{
    char payload[80];
    char frame[96];

    int n = snprintf(payload, sizeof(payload), "UP,%.1f,%.1f,%d,%d",
                     weight_g, light_pct, pir_state, alarm_state);
    if (n <= 0)
    {
        return;
    }

    uint8_t crc = CalcXorChecksum(payload, (size_t)n);
    int total = snprintf(frame, sizeof(frame), "$%s*%02X\r\n", payload, crc);
    if (total > 0)
    {
        HAL_UART_Transmit(huart, (uint8_t *)frame, (uint16_t)total, 50);
    }
}
