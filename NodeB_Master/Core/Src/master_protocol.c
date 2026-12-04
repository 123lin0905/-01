#include "master_protocol.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define UART_LINE_MAX 96

typedef struct
{
    const char *en;
    const char *cn;
    float price_per_kg; /* 单价: 元/kg */
} Product_Item_t;

static const Product_Item_t PRODUCT_LIST[9] = {
    {"Apple",  "苹果", 8.0f},
    {"Banana", "香蕉", 6.0f},
    {"Tomato", "番茄", 5.5f},
    {"Corn",   "玉米", 4.0f},
    {"Orange", "橙子", 7.0f},
    {"Potato", "土豆", 3.5f},
    {"Rice",   "水稻", 4.5f},
    {"Grape",  "葡萄", 12.0f},
    {"Peach",  "桃子", 9.0f}
};

static UART_HandleTypeDef *s_uart_a = NULL;
static UART_HandleTypeDef *s_uart_pc = NULL;

static uint8_t s_rx_a_byte = 0;
static char s_rx_a_buf[UART_LINE_MAX];
static uint8_t s_rx_a_idx = 0;
static volatile uint8_t s_a_ready = 0;
static char s_a_line[UART_LINE_MAX];

static uint8_t s_rx_pc_byte = 0;
static char s_rx_pc_buf[UART_LINE_MAX];
static uint8_t s_rx_pc_idx = 0;
static volatile uint8_t s_pc_ready = 0;
static char s_pc_line[UART_LINE_MAX];

static uint8_t CalcXorChecksum(const char *str, size_t len)
{
    uint8_t crc = 0;
    for (size_t i = 0; i < len; i++)
    {
        crc ^= (uint8_t)str[i];
    }
    return crc;
}

void MasterProto_SelectProduct(System_Config_t *cfg, uint8_t index_1_to_9)
{
    if (index_1_to_9 < 1U || index_1_to_9 > 9U) return;
    const Product_Item_t *item = &PRODUCT_LIST[index_1_to_9 - 1U];

    if (strncmp(cfg->crop_name, item->en, sizeof(cfg->crop_name) - 1) != 0)
    {
        cfg->crop_reset_req = 1;
    }
    strncpy(cfg->crop_name, item->en, sizeof(cfg->crop_name) - 1);
    cfg->crop_name[sizeof(cfg->crop_name) - 1] = '\0';

    strncpy(cfg->crop_cn, item->cn, sizeof(cfg->crop_cn) - 1);
    cfg->crop_cn[sizeof(cfg->crop_cn) - 1] = '\0';

    cfg->price_per_kg = item->price_per_kg;
    snprintf(cfg->pc_msg, sizeof(cfg->pc_msg), "%d:%s %.1f/kg", (int)index_1_to_9, cfg->crop_name, cfg->price_per_kg);
}

void MasterProto_Init(UART_HandleTypeDef *huart_node_a, UART_HandleTypeDef *huart_pc)
{
    s_uart_a = huart_node_a;
    s_uart_pc = huart_pc;
    s_rx_a_idx = 0;
    s_rx_pc_idx = 0;
    s_a_ready = 0;
    s_pc_ready = 0;

    if (s_uart_a)  HAL_UART_Receive_IT(s_uart_a, &s_rx_a_byte, 1);
    if (s_uart_pc) HAL_UART_Receive_IT(s_uart_pc, &s_rx_pc_byte, 1);
}

static void HandleByte(uint8_t byte, char *buf, uint8_t *idx, volatile uint8_t *ready, char *line_out)
{
    if (byte == '\n' || byte == '\r')
    {
        if (*idx > 0 && !(*ready))
        {
            buf[*idx] = '\0';
            strncpy(line_out, buf, UART_LINE_MAX - 1);
            line_out[UART_LINE_MAX - 1] = '\0';
            *ready = 1;
        }
        *idx = 0;
    }
    else if (*idx < (UART_LINE_MAX - 1))
    {
        buf[(*idx)++] = (char)byte;
    }
    else
    {
        *idx = 0;
    }
}

void MasterProto_RxByteCallback(UART_HandleTypeDef *huart)
{
    if (s_uart_a && huart->Instance == s_uart_a->Instance)
    {
        HandleByte(s_rx_a_byte, s_rx_a_buf, &s_rx_a_idx, &s_a_ready, s_a_line);
        HAL_UART_Receive_IT(s_uart_a, &s_rx_a_byte, 1);
    }
    else if (s_uart_pc && huart->Instance == s_uart_pc->Instance)
    {
        HandleByte(s_rx_pc_byte, s_rx_pc_buf, &s_rx_pc_idx, &s_pc_ready, s_pc_line);
        HAL_UART_Receive_IT(s_uart_pc, &s_rx_pc_byte, 1);
    }
}

void MasterProto_SendCmdToNodeA(const char *cmd, float arg)
{
    if (!s_uart_a) return;
    char payload[48];
    char frame[64];

    int n = snprintf(payload, sizeof(payload), "CMD,%s,%.1f", cmd, arg);
    if (n <= 0) return;

    uint8_t crc = CalcXorChecksum(payload, (size_t)n);
    int total = snprintf(frame, sizeof(frame), "$%s*%02X\r\n", payload, crc);
    if (total > 0)
    {
        HAL_UART_Transmit(s_uart_a, (uint8_t *)frame, (uint16_t)total, 50);
    }
}

void MasterProto_SendStatusToPC(const NodeA_Telemetry_t *telem, const System_Config_t *cfg, float total_g, uint16_t box_cnt)
{
    if (!s_uart_pc) return;
    char buf[220];
    const char *crop_disp = cfg->crop_cn[0] ? cfg->crop_cn : (cfg->crop_name[0] ? cfg->crop_name : "未设置");
    float unit_price = (cfg->price_per_kg > 0.0f) ? cfg->price_per_kg : 5.0f;
    float cur_yuan = (telem->weight_g / 1000.0f) * unit_price;
    float tot_yuan = (total_g / 1000.0f) * unit_price;

    int n = snprintf(buf, sizeof(buf),
                     "作物:%s(%.1f元/kg), 重量:%.1fg(%.2f元), 累计:%.0fg(%u箱, 共%.2f元), 光照:%.1f%%, 红外:%s, 报警:%s, 从机:%s\r\n",
                     crop_disp, unit_price,
                     telem->weight_g, cur_yuan,
                     total_g, (unsigned int)box_cnt, tot_yuan,
                     telem->light_pct,
                     telem->pir_state ? "有人" : "无人",
                     telem->alarm_state ? "报警中" : "正常",
                     telem->node_a_online ? "在线" : "离线");
    if (n > 0)
    {
        HAL_UART_Transmit(s_uart_pc, (uint8_t *)buf, (uint16_t)n, 80);
    }
}

void MasterProto_Process(NodeA_Telemetry_t *telem, System_Config_t *cfg)
{
    uint32_t now = HAL_GetTick();

    /* 1. Process telemetry from NodeA */
    if (s_a_ready)
    {
        char line[UART_LINE_MAX];
        strncpy(line, s_a_line, UART_LINE_MAX - 1);
        line[UART_LINE_MAX - 1] = '\0';
        s_a_ready = 0;

        if (strncmp(line, "$UP,", 4) == 0)
        {
            uint8_t valid = 1;
            char *star = strchr(line, '*');
            if (star != NULL)
            {
                uint8_t expected = CalcXorChecksum(line + 1, (size_t)(star - (line + 1)));
                uint8_t got = (uint8_t)strtoul(star + 1, NULL, 16);
                if (expected != got) valid = 0;
                *star = '\0';
            }

            if (valid)
            {
                float w = 0.0f, lux = 0.0f;
                int pir = 0, alm = 0;
                if (sscanf(line + 4, "%f,%f,%d,%d", &w, &lux, &pir, &alm) == 4)
                {
                    telem->weight_g = w;
                    telem->light_pct = lux;
                    telem->pir_state = (uint8_t)pir;
                    telem->alarm_state = (uint8_t)alm;
                    telem->node_a_online = 1;
                    telem->last_rx_tick = now;
                    telem->rx_packets++;
                }
            }
        }
    }

    if ((now - telem->last_rx_tick) > 1500U)
    {
        telem->node_a_online = 0;
    }

    /* 2. Process commands and crop name from PC UART2 */
    if (s_pc_ready)
    {
        char line[UART_LINE_MAX];
        strncpy(line, s_pc_line, UART_LINE_MAX - 1);
        line[UART_LINE_MAX - 1] = '\0';
        s_pc_ready = 0;

        if (strncmp(line, "TARGET=", 7) == 0)
        {
            float val = (float)atof(line + 7);
            if (val >= 10.0f && val <= 5000.0f)
            {
                cfg->target_weight_g = val;
                snprintf(cfg->pc_msg, sizeof(cfg->pc_msg), "Target=%.0fg", val);
            }
        }
        else if (strncmp(line, "LIMIT=", 6) == 0)
        {
            float val = (float)atof(line + 6);
            if (val >= 5.0f && val <= 95.0f)
            {
                cfg->light_limit_pct = val;
                MasterProto_SendCmdToNodeA("LIMIT", val);
                snprintf(cfg->pc_msg, sizeof(cfg->pc_msg), "LightLim=%.0f%%", val);
            }
        }
        else if (strncmp(line, "ALARM=", 6) == 0)
        {
            int mode = atoi(line + 6);
            if (mode >= 0 && mode <= 2)
            {
                cfg->alarm_mode = (uint8_t)mode;
                MasterProto_SendCmdToNodeA("ALARM", (float)mode);
                snprintf(cfg->pc_msg, sizeof(cfg->pc_msg), "AlarmMode=%d", mode);
            }
        }
        else if (strcmp(line, "TARE") == 0)
        {
            MasterProto_SendCmdToNodeA("TARE", 0.0f);
            snprintf(cfg->pc_msg, sizeof(cfg->pc_msg), "PC: Tare OK");
        }
        else if (strncmp(line, "CROP=", 5) == 0)
        {
            if (strncmp(cfg->crop_name, line + 5, sizeof(cfg->crop_name) - 1) != 0)
            {
                cfg->crop_reset_req = 1;
            }
            strncpy(cfg->crop_name, line + 5, sizeof(cfg->crop_name) - 1);
            cfg->crop_name[sizeof(cfg->crop_name) - 1] = '\0';
            strncpy(cfg->crop_cn, line + 5, sizeof(cfg->crop_cn) - 1);
            cfg->crop_cn[sizeof(cfg->crop_cn) - 1] = '\0';
            snprintf(cfg->pc_msg, sizeof(cfg->pc_msg), "Crop:%s", cfg->crop_name);
        }
        else
        {
            if (strncmp(cfg->crop_name, line, sizeof(cfg->crop_name) - 1) != 0)
            {
                cfg->crop_reset_req = 1;
            }
            strncpy(cfg->crop_name, line, sizeof(cfg->crop_name) - 1);
            cfg->crop_name[sizeof(cfg->crop_name) - 1] = '\0';
            strncpy(cfg->crop_cn, line, sizeof(cfg->crop_cn) - 1);
            cfg->crop_cn[sizeof(cfg->crop_cn) - 1] = '\0';
            snprintf(cfg->pc_msg, sizeof(cfg->pc_msg), "Crop:%s", cfg->crop_name);
        }
        cfg->pc_cmd_flag = 1;
    }
}
