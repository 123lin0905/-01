#ifndef __APP_UI_H
#define __APP_UI_H

#include "main.h"
#include "master_protocol.h"

typedef struct
{
    const char *id;
    const char *name;
    const char *major;
} Admin_Info_t;

void AppUI_Init(SPI_HandleTypeDef *hspi);
void AppUI_Task(SPI_HandleTypeDef *hspi, NodeA_Telemetry_t *telem, System_Config_t *cfg);

#endif /* __APP_UI_H */
