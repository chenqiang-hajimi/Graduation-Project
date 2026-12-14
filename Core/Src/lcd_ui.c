#include "lcd_ui.h"
#include "st7789.h"
#include <stdio.h>
#include <string.h>

/* 工业仪表深色配色方案 (RGB565) */
#define UI_BG_MAIN      RGB565(15, 23, 42)    /* #0F172A 深蓝灰底色 */
#define UI_BG_HEADER    RGB565(11, 17, 32)    /* #0B1120 顶栏底色 */
#define UI_BG_CARD      RGB565(30, 41, 59)    /* #1E293B 卡片底色 */
#define UI_BORDER       RGB565(51, 65, 85)    /* #334155 卡片边框 */
#define UI_TRACK_BG     RGB565(15, 23, 42)    /* 进度条槽底色 */

#define UI_TEXT_WHITE   RGB565(248, 250, 252) /* #F8FAFC 主文字 */
#define UI_TEXT_MUTED   RGB565(148, 163, 184) /* #94A3B8 次级标签 */
#define UI_ACCENT_CYAN  RGB565(56, 189, 248)  /* #38BDF8 压力读数青色 */
#define UI_LINE_CYAN    RGB565(6, 182, 212)   /* #06B6D4 顶栏强调线 */

#define UI_GREEN        RGB565(34, 197, 94)   /* #22C55E 运行/开启绿 */
#define UI_GREEN_PILL   RGB565(22, 163, 74)   /* #16A34A 采样徽章绿 */
#define UI_AMBER        RGB565(245, 158, 11)  /* #F59E0B 过渡阶段琥珀 */
#define UI_AMBER_PILL   RGB565(217, 119, 6)   /* #D97706 过渡徽章底色 */
#define UI_RED          RGB565(239, 68, 68)   /* #EF4444 堵管报警红 */
#define UI_GRAY_OFF     RGB565(100, 116, 139) /* #64748B 关闭状态灰 */
#define UI_SLATE_PILL   RGB565(51, 65, 85)    /* #334155 空闲徽章底色 */

/* 局部刷新缓存，避免无变化区域重复刷屏导致闪烁 */
static uint8_t  ui_first_update = 1;
static char     prev_val_str[10];
static char     prev_unit_str[8];
static uint8_t  prev_p_valid = 0xFF;
static uint8_t  prev_p_alarm = 0xFF;
static uint8_t  prev_valve   = 0xFF;
static uint8_t  prev_pump    = 0xFF;
static uint8_t  prev_phase   = 0xFF;
static char     prev_cycle_str[22];
static char     prev_timer_str[14];
static uint16_t prev_bar_w   = 0xFFFF;
static uint16_t prev_bar_col = 0;

static void pad_string(char *dst, size_t width, const char *src)
{
    size_t len = strlen(src);
    if (len > width)
    {
        len = width;
    }
    memcpy(dst, src, len);
    for (size_t i = len; i < width; i++)
    {
        dst[i] = ' ';
    }
    dst[width] = '\0';
}

static void draw_card_frame(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    ST7789_FillRect(x, y, w, h, UI_BG_CARD);
    ST7789_DrawRect(x, y, w, h, UI_BORDER);
}

static void draw_phase_badge(UI_GasPhase_t phase)
{
    const char *label = "  IDLE  ";
    uint16_t bg_col   = UI_SLATE_PILL;
    uint16_t fg_col   = UI_TEXT_WHITE;

    switch (phase)
    {
        case UI_PHASE_IDLE:
            label  = "  IDLE  ";
            bg_col = UI_SLATE_PILL;
            break;
        case UI_PHASE_PRE_OPEN:
            label  = "PRE-OPEN";
            bg_col = UI_AMBER_PILL;
            break;
        case UI_PHASE_SAMPLING:
            label  = "SAMPLING";
            bg_col = UI_GREEN_PILL;
            break;
        case UI_PHASE_POST_STOP:
            label  = " PURGE  ";
            bg_col = UI_AMBER_PILL;
            break;
        default:
            break;
    }

    ST7789_FillRect(236, 4, 76, 20, bg_col);
    ST7789_DrawString(242, 6, label, fg_col, bg_col, 1);
}

static void draw_actuator_card(uint16_t x, const char *title, uint8_t active,
                               const char *on_text, const char *off_text)
{
    uint16_t accent = active ? UI_GREEN : UI_BORDER;
    uint16_t dot    = active ? UI_GREEN : UI_GRAY_OFF;
    uint16_t txt    = active ? UI_GREEN : UI_GRAY_OFF;

    /* 左侧 4px 状态色条 */
    ST7789_FillRect((uint16_t)(x + 1U), 126, 4, 49, accent);
    /* 状态指示圆点 */
    ST7789_FillCircle((int16_t)(x + 24U), 150, 10, dot);
    /* 标题与状态文字 */
    ST7789_DrawString((uint16_t)(x + 44U), 131, title, UI_TEXT_MUTED, UI_BG_CARD, 1);
    ST7789_DrawString((uint16_t)(x + 44U), 151, active ? on_text : off_text, txt, UI_BG_CARD, 1);
}

void LCD_UI_Init(void)
{
    ST7789_Init();

    /* 1. 整体背景 */
    ST7789_FillScreen(UI_BG_MAIN);

    /* 2. 顶部标题栏 (y = 0..29) */
    ST7789_FillRect(0, 0, ST7789_WIDTH, 28, UI_BG_HEADER);
    ST7789_DrawString(10, 6, "FLUE GAS MONITOR", UI_TEXT_WHITE, UI_BG_HEADER, 1);
    ST7789_FillRect(0, 28, ST7789_WIDTH, 2, UI_LINE_CYAN);

    /* 3. 压力主显示卡片 (y = 36..118) */
    draw_card_frame(10, 36, 300, 83);
    ST7789_DrawString(20, 42, "PRESSURE (+/-100kPa)", UI_TEXT_MUTED, UI_BG_CARD, 1);

    /* 4. 电磁阀 & 采样泵双卡片 (y = 125..175) */
    draw_card_frame(10, 125, 146, 51);
    draw_card_frame(164, 125, 146, 51);

    /* 5. 采样周期与进度条卡片 (y = 182..233) */
    draw_card_frame(10, 182, 300, 52);
    ST7789_FillRect(20, 211, 280, 14, UI_TRACK_BG);
    ST7789_DrawRect(20, 211, 280, 14, UI_BORDER);

    /* 重置局部刷新缓存 */
    ui_first_update   = 1;
    prev_val_str[0]   = '\0';
    prev_unit_str[0]  = '\0';
    prev_cycle_str[0] = '\0';
    prev_timer_str[0] = '\0';
    prev_p_valid      = 0xFF;
    prev_p_alarm      = 0xFF;
    prev_valve        = 0xFF;
    prev_pump         = 0xFF;
    prev_phase        = 0xFF;
    prev_bar_w        = 0xFFFF;
    prev_bar_col      = 0;

    /* 绘制完静态界面后再打开背光，消除上电花屏 */
    ST7789_Backlight(1);
}

void LCD_UI_Update(const LCD_UI_Data_t *data)
{
    if (data == NULL)
    {
        return;
    }

    /* 1. 顶栏阶段徽章 */
    if (ui_first_update || prev_phase != (uint8_t)data->phase)
    {
        prev_phase = (uint8_t)data->phase;
        draw_phase_badge(data->phase);
    }

    /* 2. RS485 通信与堵管报警状态指示 */
    uint8_t alarm_state = data->pressure_valid ? data->pressure_alarm : 0U;
    if (ui_first_update || prev_p_valid != data->pressure_valid || prev_p_alarm != alarm_state)
    {
        uint16_t dot_col = UI_AMBER;
        const char *st_txt = "WAIT ";
        if (data->pressure_valid)
        {
            if (alarm_state)
            {
                dot_col = UI_RED;
                st_txt  = "BLOCK";
            }
            else
            {
                dot_col = UI_GREEN;
                st_txt  = "LIVE ";
            }
        }
        ST7789_FillCircle(244, 50, 4, dot_col);
        ST7789_DrawString(254, 42, st_txt, dot_col, UI_BG_CARD, 1);
    }

    /* 3. 压力大字读数 (24x48) 与单位 (16x32) */
    char raw_val[16];
    char val_buf[10];
    if (data->pressure_valid)
    {
        uint8_t dec = (data->pressure_dec > 4U) ? 4U : data->pressure_dec;
        snprintf(raw_val, sizeof(raw_val), "%.*f", (int)dec, data->pressure_val);
    }
    else
    {
        snprintf(raw_val, sizeof(raw_val), "---.-");
    }
    pad_string(val_buf, 8, raw_val);

    uint8_t need_val_redraw = ui_first_update ||
                              (strcmp(prev_val_str, val_buf) != 0) ||
                              (prev_p_valid != data->pressure_valid) ||
                              (prev_p_alarm != alarm_state);
    prev_p_valid = data->pressure_valid;
    prev_p_alarm = alarm_state;

    if (need_val_redraw)
    {
        strcpy(prev_val_str, val_buf);
        uint16_t val_col = UI_GRAY_OFF;
        if (data->pressure_valid)
        {
            val_col = alarm_state ? UI_RED : UI_ACCENT_CYAN;
        }
        ST7789_DrawString(20, 64, val_buf, val_col, UI_BG_CARD, 3);
    }

    char unit_buf[8];
    const char *unit_src = (data->pressure_valid && data->pressure_unit != NULL && data->pressure_unit[0] != '\0')
                           ? data->pressure_unit : "kPa";
    pad_string(unit_buf, 5, unit_src);
    if (ui_first_update || strcmp(prev_unit_str, unit_buf) != 0)
    {
        strcpy(prev_unit_str, unit_buf);
        ST7789_DrawString(220, 78, unit_buf, UI_TEXT_WHITE, UI_BG_CARD, 2);
    }

    /* 4. 电磁阀状态卡片 */
    if (ui_first_update || prev_valve != data->valve_open)
    {
        prev_valve = data->valve_open;
        draw_actuator_card(10, "VALVE", data->valve_open, "OPEN ", "CLOSE");
    }

    /* 5. 采样泵状态卡片 */
    if (ui_first_update || prev_pump != data->pump_on)
    {
        prev_pump = data->pump_on;
        draw_actuator_card(164, "PUMP", data->pump_on, "RUN  ", "STOP ");
    }

    /* 6. 采样周期文字与倒计时 */
    char raw_cycle[24];
    char cycle_buf[22];
    snprintf(raw_cycle, sizeof(raw_cycle), "SMP:%.1fs CYC:%.1fs",
             (float)data->sample_time_ms / 1000.0f,
             (float)data->cycle_total_ms / 1000.0f);
    pad_string(cycle_buf, 20, raw_cycle);
    if (ui_first_update || strcmp(prev_cycle_str, cycle_buf) != 0)
    {
        strcpy(prev_cycle_str, cycle_buf);
        ST7789_DrawString(20, 189, cycle_buf, UI_TEXT_MUTED, UI_BG_CARD, 1);
    }

    uint32_t elapsed = data->phase_elapsed_ms;
    uint32_t total   = (data->phase_total_ms > 0U) ? data->phase_total_ms : 1U;
    if (elapsed > total)
    {
        elapsed = total;
    }

    char raw_timer[16];
    char timer_buf[14];
    snprintf(raw_timer, sizeof(raw_timer), "%4.1f/%4.1fs",
             (float)elapsed / 1000.0f, (float)total / 1000.0f);
    pad_string(timer_buf, 10, raw_timer);
    if (ui_first_update || strcmp(prev_timer_str, timer_buf) != 0)
    {
        strcpy(prev_timer_str, timer_buf);
        ST7789_DrawString(220, 189, timer_buf, UI_TEXT_WHITE, UI_BG_CARD, 1);
    }

    /* 7. 阶段进度条（局部增量刷新，无闪烁） */
    const uint16_t bar_max_w = 276U;
    uint16_t bar_w = (uint16_t)((elapsed * (uint32_t)bar_max_w) / total);
    uint16_t bar_col = UI_LINE_CYAN;
    if (data->phase == UI_PHASE_SAMPLING)
    {
        bar_col = UI_GREEN;
    }
    else if (data->phase == UI_PHASE_PRE_OPEN || data->phase == UI_PHASE_POST_STOP)
    {
        bar_col = UI_AMBER;
    }

    if (ui_first_update || bar_col != prev_bar_col || bar_w < prev_bar_w)
    {
        if (bar_w > 0U)
        {
            ST7789_FillRect(22, 213, bar_w, 10, bar_col);
        }
        if (bar_w < bar_max_w)
        {
            ST7789_FillRect((uint16_t)(22U + bar_w), 213,
                            (uint16_t)(bar_max_w - bar_w), 10, UI_TRACK_BG);
        }
        prev_bar_w   = bar_w;
        prev_bar_col = bar_col;
    }
    else if (bar_w > prev_bar_w)
    {
        ST7789_FillRect((uint16_t)(22U + prev_bar_w), 213,
                        (uint16_t)(bar_w - prev_bar_w), 10, bar_col);
        prev_bar_w = bar_w;
    }

    ui_first_update = 0;
}
