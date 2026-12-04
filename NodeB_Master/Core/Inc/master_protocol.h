#ifndef __MASTER_PROTOCOL_H
#define __MASTER_PROTOCOL_H

#include "main.h"

typedef struct
{
    float weight_g;
    float light_pct;
    uint8_t pir_state;
    uint8_t alarm_state;
    uint8_t node_a_online;
    uint32_t last_rx_tick;
    uint32_t rx_packets;
} NodeA_Telemetry_t;

typedef struct
{
    float target_weight_g;
    float light_limit_pct;
    uint8_t alarm_mode; /* 0:AUTO, 1:FORCE_ON, 2:FORCE_OFF */
    char pc_msg[22];
    uint8_t pc_cmd_flag;
    char crop_name[16];
    uint8_t crop_reset_req;
    char crop_cn[16];
    float price_per_kg;
} System_Config_t;

void MasterProto_Init(UART_HandleTypeDef *huart_node_a, UART_HandleTypeDef *huart_pc);
void MasterProto_RxByteCallback(UART_HandleTypeDef *huart);
void MasterProto_Process(NodeA_Telemetry_t *telem, System_Config_t *cfg);

void MasterProto_SelectProduct(System_Config_t *cfg, uint8_t index_1_to_9);
void MasterProto_SendCmdToNodeA(const char *cmd, float arg);
void MasterProto_SendStatusToPC(const NodeA_Telemetry_t *telem, const System_Config_t *cfg, float total_g, uint16_t box_cnt);

#endif /* __MASTER_PROTOCOL_H */
