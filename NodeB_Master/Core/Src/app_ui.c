#include "app_ui.h"
#include "bsp_lcd.h"
#include "bsp_keypad.h"
#include <stdio.h>
#include <string.h>

typedef enum
{
    UI_STATE_LOCK = 0,
    UI_STATE_BOOT,
    UI_STATE_PAGE1,
    UI_STATE_PAGE2,
    UI_STATE_PAGE3,
    UI_STATE_PAGE4
} UI_State_t;

/* 多管理员登录表（可继续往后添加） */
static const Admin_Info_t ADMIN_LIST[] = {
    {"42411309", "Yang Lan",     "CompSci (CS)"},
    {"42411105", "Wu Mingqiang", "CompSci (CS)"}
};
#define ADMIN_COUNT (sizeof(ADMIN_LIST) / sizeof(ADMIN_LIST[0]))

static uint8_t s_admin_idx = 0;

static UI_State_t s_state = UI_STATE_LOCK;
static UI_State_t s_prev_state = (UI_State_t)0xFF;
static char s_id_input[12] = {0};
static uint8_t s_id_len = 0;
static uint8_t s_lock_err = 0;

static uint32_t s_boot_tick = 0;
static uint32_t s_invalid_key_tick = 0;
static uint8_t s_invalid_popup_drawn = 0;

static float s_total_weight_g = 0.0f;
static uint16_t s_box_count = 1;

/* 非阻塞蜂鸣器控制（低电平触发：GPIO_PIN_RESET 响，GPIO_PIN_SET 停） */
#define BEEP_ON_LEVEL   GPIO_PIN_RESET
#define BEEP_OFF_LEVEL  GPIO_PIN_SET

static uint8_t s_beep_pulses = 0;
static uint8_t s_beep_on = 0;
static uint32_t s_beep_tick = 0;

static void Beep_Trigger(uint8_t pulses)
{
    s_beep_pulses = pulses * 2U;
    s_beep_on = 1;
    s_beep_tick = HAL_GetTick();
    HAL_GPIO_WritePin(BEEP_GPIO_Port, BEEP_Pin, BEEP_ON_LEVEL);
}

static void Beep_Update(uint8_t alarm_active)
{
    uint32_t now = HAL_GetTick();

    if (s_beep_pulses > 0)
    {
        if ((now - s_beep_tick) >= 65U)
        {
            s_beep_tick = now;
            s_beep_pulses--;
            s_beep_on = !s_beep_on;
            HAL_GPIO_WritePin(BEEP_GPIO_Port, BEEP_Pin,
                              (s_beep_on && s_beep_pulses > 0) ? BEEP_ON_LEVEL : BEEP_OFF_LEVEL);
        }
        return;
    }

    if (alarm_active)
    {
        uint8_t pulse = ((now / 250U) % 2U == 0U) ? 1U : 0U;
        HAL_GPIO_WritePin(BEEP_GPIO_Port, BEEP_Pin, pulse ? BEEP_ON_LEVEL : BEEP_OFF_LEVEL);
    }
    else
    {
        HAL_GPIO_WritePin(BEEP_GPIO_Port, BEEP_Pin, BEEP_OFF_LEVEL);
    }
}

/* 板载共阳极 RGB 灯控制（低电平点亮）：G=PA15, R=PB5, B=PB2 */
static void RGB_Set(uint8_t r, uint8_t g, uint8_t b)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5,  r ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, g ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2,  b ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static void LED_Update(const NodeA_Telemetry_t *telem, const System_Config_t *cfg)
{
    uint32_t now = HAL_GetTick();
    uint8_t blink_fast = ((now / 150U) % 2U == 0U);
    uint8_t blink_slow = ((now / 400U) % 2U == 0U);

    if (s_state == UI_STATE_LOCK)
    {
        RGB_Set(s_lock_err ? 1U : 0U, 0U, s_lock_err ? 0U : 1U);
        HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(LED_Y_GPIO_Port, LED_Y_Pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin, s_lock_err ? GPIO_PIN_SET : GPIO_PIN_RESET);
        return;
    }

    if (telem->alarm_state)
    {
        RGB_Set(blink_fast, 0U, 0U);
        HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(LED_Y_GPIO_Port, LED_Y_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin, blink_fast ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
    else if (!telem->node_a_online ||
             telem->weight_g > (cfg->target_weight_g * 1.1f) ||
             telem->light_pct < cfg->light_limit_pct)
    {
        RGB_Set(blink_slow, blink_slow, 0U);
        HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(LED_Y_GPIO_Port, LED_Y_Pin, blink_slow ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin, GPIO_PIN_RESET);
    }
    else
    {
        RGB_Set(0U, 1U, 0U);
        HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(LED_Y_GPIO_Port, LED_Y_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin, GPIO_PIN_RESET);
    }
}

static void HandleKey(char key, NodeA_Telemetry_t *telem, System_Config_t *cfg)
{
    if (key == 0) return;

    if (s_state == UI_STATE_LOCK)
    {
        s_lock_err = 0;
        if (key >= '0' && key <= '9')
        {
            if (s_id_len < 10)
            {
                s_id_input[s_id_len++] = key;
                s_id_input[s_id_len] = '\0';
                Beep_Trigger(1);
            }
            else
            {
                Beep_Trigger(2);
            }
        }
        else if (key == '*')
        {
            if (s_id_len > 0)
            {
                s_id_input[--s_id_len] = '\0';
            }
            Beep_Trigger(1);
        }
        else if (key == '#')
        {
            int8_t found = -1;
            for (uint8_t i = 0; i < ADMIN_COUNT; i++)
            {
                if (strcmp(s_id_input, ADMIN_LIST[i].id) == 0)
                {
                    found = (int8_t)i;
                    break;
                }
            }
            if (found >= 0)
            {
                s_admin_idx = (uint8_t)found;
                s_total_weight_g = 0.0f;
                s_box_count = 1;
                Beep_Trigger(1);
                s_state = UI_STATE_BOOT;
                s_boot_tick = HAL_GetTick();
            }
            else
            {
                s_lock_err = 1;
                s_id_len = 0;
                s_id_input[0] = '\0';
                Beep_Trigger(2);
            }
        }
        else
        {
            Beep_Trigger(2);
        }
        return;
    }

    if (s_state == UI_STATE_BOOT)
    {
        Beep_Trigger(1);
        s_state = UI_STATE_PAGE1;
        return;
    }

    /* 功能页按 # 键退出登录返回锁屏 */
    if (key == '#')
    {
        Beep_Trigger(1);
        s_id_len = 0;
        s_id_input[0] = '\0';
        s_lock_err = 0;
        s_state = UI_STATE_LOCK;
        return;
    }

    if (key == 'A' || key == 'B')
    {
        Beep_Trigger(1);
        if (s_state == UI_STATE_PAGE1)
        {
            /* 主页分流：A进称重，B进光感防盗 */
            s_state = (key == 'A') ? UI_STATE_PAGE2 : UI_STATE_PAGE3;
        }
        else if (s_state == UI_STATE_PAGE2)
        {
            /* 称重页：A进上传页，B回主页 */
            s_state = (key == 'A') ? UI_STATE_PAGE4 : UI_STATE_PAGE1;
        }
        else if (s_state == UI_STATE_PAGE4)
        {
            /* 上传页：A回主页，B回称重页 */
            s_state = (key == 'A') ? UI_STATE_PAGE1 : UI_STATE_PAGE2;
        }
        else
        {
            /* 光感防盗页(P3)：A或B都回主页 */
            s_state = UI_STATE_PAGE1;
        }
        return;
    }

    if ((s_state == UI_STATE_PAGE2 || s_state == UI_STATE_PAGE4) && (key >= '1' && key <= '9'))
    {
        Beep_Trigger(1);
        MasterProto_SelectProduct(cfg, (uint8_t)(key - '0'));
        if (cfg->crop_reset_req)
        {
            cfg->crop_reset_req = 0;
            s_total_weight_g = 0.0f;
            s_box_count = 1;
        }
        return;
    }

    if (s_state == UI_STATE_PAGE2 && key == 'C')
    {
        Beep_Trigger(1);
        MasterProto_SendCmdToNodeA("TARE", 0.0f);
        return;
    }
    if (s_state == UI_STATE_PAGE2 && key == '*')
    {
        Beep_Trigger(1);
        s_total_weight_g += telem->weight_g;
        s_box_count++;
        return;
    }
    if (s_state == UI_STATE_PAGE2 && key == 'D')
    {
        if (s_box_count > 1U)
        {
            Beep_Trigger(1);
            s_box_count--;
            if (s_box_count <= 1U || s_total_weight_g <= telem->weight_g)
            {
                s_total_weight_g = 0.0f;
            }
            else
            {
                s_total_weight_g -= telem->weight_g;
            }
        }
        else
        {
            Beep_Trigger(2);
        }
        return;
    }
    if (s_state == UI_STATE_PAGE3 && key == 'D')
    {
        Beep_Trigger(1);
        cfg->alarm_mode = (cfg->alarm_mode + 1U) % 3U;
        MasterProto_SendCmdToNodeA("ALARM", (float)cfg->alarm_mode);
        return;
    }
    if (s_state == UI_STATE_PAGE4 && key == 'C')
    {
        Beep_Trigger(1);
        float rep_total = s_total_weight_g + telem->weight_g;
        MasterProto_SendStatusToPC(telem, cfg, rep_total, s_box_count);
        return;
    }
    if (s_state == UI_STATE_PAGE4 && key == '*')
    {
        Beep_Trigger(1);
        s_total_weight_g = 0.0f;
        s_box_count = 1;
        snprintf(cfg->pc_msg, sizeof(cfg->pc_msg), "Total Reset (1)");
        return;
    }

    Beep_Trigger(2);
    s_invalid_key_tick = HAL_GetTick();
}

static void DrawTopBar(const char *title, const NodeA_Telemetry_t *telem, uint8_t force_bg)
{
    if (force_bg)
    {
        LCD_FillRect(0, 0, LCD_WIDTH, 18, COLOR_DARKGRN);
        LCD_ShowString(4, 5, title, COLOR_WHITE, COLOR_DARKGRN, 1);
    }
    LCD_ShowString(114, 5, telem->node_a_online ? "[A:OK]" : "[A:--]",
                   telem->node_a_online ? COLOR_GREEN : COLOR_YELLOW, COLOR_DARKGRN, 1);
}

static void RenderCenterThiefAlarm(uint32_t now)
{
    uint8_t f = (uint8_t)((now / 250U) % 2U);
    LCD_DrawBitmapScaled(44, 20, 24, 24,
                         f ? BMP_THIEF_F1_24x24 : BMP_THIEF_F2_24x24,
                         f ? COLOR_RED : COLOR_YELLOW, COLOR_BLACK, 3);
    LCD_ShowString(26, 96, "! INTRUDER ALERT !",
                   f ? COLOR_YELLOW : COLOR_RED, COLOR_BLACK, 1);
}

static void RenderUI(const NodeA_Telemetry_t *telem, const System_Config_t *cfg)
{
    static uint8_t s_prev_alarm = 0;
    char line[32];
    uint32_t now = HAL_GetTick();
    uint8_t page_changed = (s_state != s_prev_state);

    if ((s_state == UI_STATE_PAGE1 || s_state == UI_STATE_PAGE3) &&
        (s_prev_alarm != telem->alarm_state))
    {
        s_prev_alarm = telem->alarm_state;
        page_changed = 1;
    }

    /* 弹窗结束时清一次局部背景 */
    uint8_t show_invalid = (s_invalid_key_tick != 0 && (now - s_invalid_key_tick) < 1000U);
    if (!show_invalid && s_invalid_popup_drawn)
    {
        s_invalid_popup_drawn = 0;
        page_changed = 1;
    }

    if (page_changed)
    {
        s_prev_state = s_state;
        LCD_FillScreen(COLOR_BLACK);
    }

    if (s_state == UI_STATE_LOCK)
    {
        if (page_changed)
        {
            LCD_FillRect(0, 0, LCD_WIDTH, 20, COLOR_NAVY);
            LCD_ShowString(18, 6, "[LOCK] SMART AGRI", COLOR_CYAN, COLOR_NAVY, 1);
            LCD_ShowString(10, 30, "Enter Student ID:", COLOR_WHITE, COLOR_BLACK, 1);
            LCD_DrawRect(10, 44, 140, 28, COLOR_CYAN);
            LCD_ShowString(10, 108, "[*]:Del      [#]:Unlock", COLOR_YELLOW, COLOR_BLACK, 1);
        }
        snprintf(line, sizeof(line), "%-10s", s_id_input[0] ? s_id_input : "________");
        LCD_ShowString(18, 50, line, COLOR_WHITE, COLOR_BLACK, 2);

        if (s_lock_err)
        {
            LCD_ShowString(22, 82, "Wrong ID! Retry  ", COLOR_RED, COLOR_BLACK, 1);
        }
        else
        {
            LCD_ShowString(22, 82, "                 ", COLOR_BLACK, COLOR_BLACK, 1);
        }
    }
    else if (s_state == UI_STATE_BOOT)
    {
        if (page_changed)
        {
            const Admin_Info_t *adm = &ADMIN_LIST[s_admin_idx];
            LCD_FillRect(0, 0, LCD_WIDTH, 20, COLOR_DARKGRN);
            LCD_ShowString(20, 6, "SMART AGRI SYSTEM", COLOR_WHITE, COLOR_DARKGRN, 1);
            LCD_DrawBitmapScaled(6, 34, 32, 32, BMP_AGRI_LOGO_32x32, COLOR_GREEN, COLOR_BLACK, 2);
            LCD_ShowString(76, 34, adm->name,  COLOR_CYAN,   COLOR_BLACK, 1);
            LCD_ShowString(76, 50, adm->id,    COLOR_YELLOW, COLOR_BLACK, 1);
            LCD_ShowString(76, 66, adm->major, COLOR_WHITE,  COLOR_BLACK, 1);
            LCD_ShowString(76, 86, "NodeA+B Ready", COLOR_GREEN,  COLOR_BLACK, 1);
        }
    }
    else if (s_state == UI_STATE_PAGE1)
    {
        DrawTopBar("P1: Overview", telem, page_changed);
        if (page_changed)
        {
            LCD_ShowString(4, 112, "[A]Weigh [B]Sec [#]Lock", COLOR_CYAN, COLOR_BLACK, 1);
        }
        if (telem->alarm_state)
        {
            RenderCenterThiefAlarm(now);
        }
        else
        {
            if (page_changed)
            {
                snprintf(line, sizeof(line), "Admin: %-12s", ADMIN_LIST[s_admin_idx].name);
                LCD_ShowString(6, 92, line, COLOR_CYAN, COLOR_BLACK, 1);
            }
            snprintf(line, sizeof(line), "Weight: %7.1f g ", telem->weight_g);
            LCD_ShowString(6, 26, line, COLOR_WHITE, COLOR_BLACK, 1);

            uint8_t low_lux = (telem->light_pct < cfg->light_limit_pct) ? 1U : 0U;
            snprintf(line, sizeof(line), "Light : %5.1f %% %-4s", telem->light_pct, low_lux ? "LOW!" : "OK  ");
            LCD_ShowString(6, 44, line, low_lux ? COLOR_YELLOW : COLOR_GREEN, COLOR_BLACK, 1);

            snprintf(line, sizeof(line), "PIR   : %-3s", telem->pir_state ? "MOV" : "OFF");
            LCD_ShowString(6, 64, line, telem->pir_state ? COLOR_YELLOW : COLOR_WHITE, COLOR_BLACK, 1);

            snprintf(line, sizeof(line), "Status: SAFE  ");
            LCD_ShowString(78, 64, line, COLOR_GREEN, COLOR_BLACK, 1);
        }
    }
    else if (s_state == UI_STATE_PAGE2)
    {
        DrawTopBar("P2: Weighing", telem, page_changed);
        if (page_changed)
        {
            LCD_DrawRect(6, 58, 148, 16, COLOR_WHITE);
            LCD_ShowString(4, 112, "[C]Tare [A]Up [B]Home", COLOR_CYAN, COLOR_BLACK, 1);
        }

        snprintf(line, sizeof(line), "%7.1fg ", telem->weight_g);
        LCD_ShowString(6, 28, line, COLOR_YELLOW, COLOR_BLACK, 2);

        const char *grade = "UNDER";
        uint16_t g_col = COLOR_YELLOW;
        if (telem->weight_g > cfg->target_weight_g * 1.1f) { grade = "OVER!"; g_col = COLOR_RED; }
        else if (telem->weight_g >= cfg->target_weight_g * 0.9f) { grade = "PASS!"; g_col = COLOR_GREEN; }
        LCD_ShowString(118, 34, grade, g_col, COLOR_BLACK, 1);

        /* 图形化进度条 */
        float ratio = telem->weight_g / cfg->target_weight_g;
        if (ratio > 1.0f) ratio = 1.0f;
        if (ratio < 0.0f) ratio = 0.0f;
        uint16_t fill_w = (uint16_t)(ratio * 144.0f);
        if (fill_w > 0) LCD_FillRect(8, 60, fill_w, 12, g_col);
        if (fill_w < 144) LCD_FillRect(8 + fill_w, 60, 144 - fill_w, 12, COLOR_DARKGRAY);

        snprintf(line, sizeof(line), "Crop:%-8s T:%.0fg ", cfg->crop_name, cfg->target_weight_g);
        LCD_ShowString(6, 82, line, COLOR_WHITE, COLOR_BLACK, 1);
        snprintf(line, sizeof(line), "Total : %6.0fg (%u) ", s_total_weight_g + telem->weight_g, (unsigned int)s_box_count);
        LCD_ShowString(6, 96, line, COLOR_GREEN, COLOR_BLACK, 1);
    }
    else if (s_state == UI_STATE_PAGE3)
    {
        DrawTopBar("P3: Light & Sec", telem, page_changed);
        if (page_changed)
        {
            LCD_ShowString(4, 112, "[D]Mode [A/B]Home [#]Lk", COLOR_CYAN, COLOR_BLACK, 1);
        }

        if (telem->alarm_state)
        {
            RenderCenterThiefAlarm(now);
        }
        else
        {
            if (page_changed)
            {
                LCD_DrawRect(6, 48, 148, 14, COLOR_WHITE);
            }

            uint8_t low_lux = (telem->light_pct < cfg->light_limit_pct) ? 1U : 0U;
            snprintf(line, sizeof(line), "Light: %5.1f%% [%s]", telem->light_pct, low_lux ? "LOW!" : "GOOD");
            LCD_ShowString(6, 28, line, low_lux ? COLOR_YELLOW : COLOR_GREEN, COLOR_BLACK, 1);

            /* 图形化光照强度条 + 阈值标线 */
            uint16_t fill_w = (uint16_t)((telem->light_pct / 100.0f) * 144.0f);
            if (fill_w > 144) fill_w = 144;
            uint16_t bar_col = low_lux ? COLOR_ORANGE : COLOR_CYAN;
            if (fill_w > 0) LCD_FillRect(8, 50, fill_w, 10, bar_col);
            if (fill_w < 144) LCD_FillRect(8 + fill_w, 50, 144 - fill_w, 10, COLOR_DARKGRAY);
            uint16_t lim_x = 8 + (uint16_t)((cfg->light_limit_pct / 100.0f) * 144.0f);
            LCD_DrawLine(lim_x, 46, lim_x, 64, COLOR_WHITE);

            const char *mode_str = (cfg->alarm_mode == 1) ? "ON  " : ((cfg->alarm_mode == 2) ? "OFF " : "AUTO");
            snprintf(line, sizeof(line), "PIR : %-3s Mode:%s", telem->pir_state ? "MOV" : "OFF", mode_str);
            LCD_ShowString(6, 72, line, COLOR_WHITE, COLOR_BLACK, 1);

            snprintf(line, sizeof(line), "Alarm: SAFE    ");
            LCD_ShowString(6, 90, line, COLOR_GREEN, COLOR_BLACK, 1);
        }
    }
    else if (s_state == UI_STATE_PAGE4)
    {
        DrawTopBar("P4: PC & Set", telem, page_changed);
        if (page_changed)
        {
            LCD_ShowString(6, 62, "PC Msg:", COLOR_YELLOW, COLOR_BLACK, 1);
            LCD_DrawRect(6, 74, 148, 24, COLOR_DARKGRAY);
            LCD_ShowString(4, 112, "[C]Up [A]Home [B]Weigh", COLOR_CYAN, COLOR_BLACK, 1);
        }
        snprintf(line, sizeof(line), "Target  : %5.0f g ", cfg->target_weight_g);
        LCD_ShowString(6, 28, line, COLOR_WHITE, COLOR_BLACK, 1);
        snprintf(line, sizeof(line), "LightLim: %5.0f %% ", cfg->light_limit_pct);
        LCD_ShowString(6, 44, line, COLOR_WHITE, COLOR_BLACK, 1);

        snprintf(line, sizeof(line), "%-22s", cfg->pc_msg[0] ? cfg->pc_msg : "(Wait PC UART2...)");
        LCD_ShowString(10, 82, line, COLOR_CYAN, COLOR_BLACK, 1);
    }

    if (show_invalid)
    {
        s_invalid_popup_drawn = 1;
        LCD_FillRect(30, 48, 100, 26, COLOR_RED);
        LCD_DrawRect(30, 48, 100, 26, COLOR_WHITE);
        LCD_ShowString(44, 57, "Invalid Key!", COLOR_WHITE, COLOR_RED, 1);
    }
}

void AppUI_Init(SPI_HandleTypeDef *hspi)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    HAL_GPIO_WritePin(BEEP_GPIO_Port, BEEP_Pin, BEEP_OFF_LEVEL);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2 | GPIO_PIN_5, GPIO_PIN_SET);

    GPIO_InitStruct.Pin = GPIO_PIN_15;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_2 | GPIO_PIN_5;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    LCD_Init(hspi);
    s_state = UI_STATE_LOCK;
    s_prev_state = (UI_State_t)0xFF;
    s_id_len = 0;
    s_id_input[0] = '\0';
}

void AppUI_Task(SPI_HandleTypeDef *hspi, NodeA_Telemetry_t *telem, System_Config_t *cfg)
{
    (void)hspi;
    static uint32_t tick_key = 0;
    static uint32_t tick_lcd = 0;
    uint32_t now = HAL_GetTick();

    if (cfg->crop_cn[0] == '\0')
    {
        MasterProto_SelectProduct(cfg, 1);
        cfg->crop_reset_req = 0;
    }

    if (cfg->crop_reset_req)
    {
        cfg->crop_reset_req = 0;
        s_total_weight_g = 0.0f;
        s_box_count = 1;
    }

    if (s_state == UI_STATE_BOOT && (now - s_boot_tick) >= 2500U)
    {
        s_state = UI_STATE_PAGE1;
    }

    if ((now - tick_key) >= 15U)
    {
        tick_key = now;
        char key = Keypad_Scan();
        HandleKey(key, telem, cfg);
    }

    Beep_Update((s_state != UI_STATE_LOCK) ? telem->alarm_state : 0U);
    LED_Update(telem, cfg);

    if ((now - tick_lcd) >= 120U)
    {
        tick_lcd = now;
        RenderUI(telem, cfg);
    }
}
