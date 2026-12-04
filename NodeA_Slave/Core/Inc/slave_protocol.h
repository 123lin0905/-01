#ifndef __SLAVE_PROTOCOL_H
#define __SLAVE_PROTOCOL_H

#include "main.h"

typedef enum
{
    ALARM_MODE_AUTO = 0,
    ALARM_MODE_FORCE_ON = 1,
    ALARM_MODE_FORCE_OFF = 2
} Slave_AlarmMode_t;

typedef struct
{
    uint8_t tare_req;
    Slave_AlarmMode_t alarm_mode;
    float light_limit_pct;
} Slave_CtrlState_t;

void SlaveProto_Init(UART_HandleTypeDef *huart);
void SlaveProto_RxByteCallback(UART_HandleTypeDef *huart);
void SlaveProto_Process(Slave_CtrlState_t *ctrl);
void SlaveProto_SendTelemetry(UART_HandleTypeDef *huart,
                              float weight_g,
                              float light_pct,
                              uint8_t pir_state,
                              uint8_t alarm_state);

#endif /* __SLAVE_PROTOCOL_H */
