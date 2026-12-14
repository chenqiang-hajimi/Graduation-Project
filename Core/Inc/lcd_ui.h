#ifndef TRANSMIT_LCD_UI_H
#define TRANSMIT_LCD_UI_H

#include <stdint.h>

typedef enum
{
    UI_PHASE_IDLE = 0,       /* 空闲等待（阀关、泵停） */
    UI_PHASE_PRE_OPEN,       /* 开阀预等待 */
    UI_PHASE_SAMPLING,       /* 开泵采样中 */
    UI_PHASE_POST_STOP       /* 停泵泄压等待 */
} UI_GasPhase_t;

typedef struct
{
    uint8_t       pressure_valid;   /* 是否已收到有效压力数据 (0/1) */
    uint8_t       pressure_alarm;   /* 管路负压堵塞报警 (0=正常, 1=堵塞) */
    float         pressure_val;     /* 当前压力值 (kPa, 量程 ±100 kPa) */
    uint8_t       pressure_dec;     /* 小数位数 (0~4) */
    const char   *pressure_unit;    /* 单位字符串，如 "kPa", "MPa" */

    uint8_t       valve_open;       /* 电磁阀状态: 1=OPEN, 0=CLOSE */
    uint8_t       pump_on;          /* 采样泵状态: 1=RUN,  0=STOP  */

    UI_GasPhase_t phase;            /* 当前气路阶段 */
    uint32_t      phase_elapsed_ms; /* 当前阶段已运行时间 (ms) */
    uint32_t      phase_total_ms;   /* 当前阶段总时长 (ms) */
    uint32_t      sample_time_ms;   /* 单次采样时长 (ms) */
    uint32_t      cycle_total_ms;   /* 完整周期总时长 (ms) */
} LCD_UI_Data_t;

void LCD_UI_Init(void);
void LCD_UI_Update(const LCD_UI_Data_t *data);

#endif /* TRANSMIT_LCD_UI_H */
