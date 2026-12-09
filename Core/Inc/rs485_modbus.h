//
// Created by cq on 2026/12/9.
//

#ifndef TRANSMIT_RS485_MODBUS_H
#define TRANSMIT_RS485_MODBUS_H

#include "main.h"
#include <stdint.h>
/* 协议 V4.4 默认参数 */
#define MODBUS_SLAVE_ADDR   0x01    // 出厂默认从机地址 1
#define MODBUS_FUNC_READ    0x03    // 读寄存器功能码（支持 0x03 或 0x04）
#define MODBUS_REG_START    0x0002  // 从 0x0002 起连续读：单位 + 小数位 + 测量值
#define MODBUS_REG_COUNT    0x0003  // 连续读 3 个寄存器
#define RS485_RX_BUF_SIZE   64
typedef struct
{
    uint16_t    unit_code;   // 0x0002: 单位编号 (0~23)
    const char *unit_str;    // 单位字符串，如 "kPa", "MPa"
    uint16_t    decimals;    // 0x0003: 小数位数 (0~4)
    int16_t     raw_value;   // 0x0004: 有符号 16 位测量值 (-32768~32767)
    float       value;       // 实际压力值 = raw_value / 10^decimals
} PressureData_t;
void     RS485_Modbus_Init(void);
void     RS485_Modbus_Request(void);
uint8_t  RS485_Modbus_Parse(PressureData_t *out_data);
uint16_t Modbus_CRC16(const uint8_t *buf, uint16_t len);

#endif //TRANSMIT_RS485_MODBUS_H
