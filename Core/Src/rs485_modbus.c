//
// Created by cq on 2026/12/9.
//

#include "rs485_modbus.h"
#include "usart.h"
#include <string.h>

static volatile uint8_t  s_rx_done = 0;
static volatile uint16_t s_rx_len  = 0;
static uint8_t           s_rx_frame[RS485_RX_BUF_SIZE];
static uint8_t           s_rx_dma_buf[RS485_RX_BUF_SIZE];

/* 协议 V4.4 压力单位对照表 (寄存器 0x0002: 0~23) */
static const char *const s_unit_table[24] = {
    "MPa", "kPa", "Pa", "Bar", "mBar", "kg/cm2", "psi", "mH2O",
    "mmH2O", "inH2O", "H2O", "mHg", "mmHg", "inHg", "atm", "Torr",
    "m", "cm", "mm", "Kg", "C", "PH", "F", ""
};

/* 小数位除数表 (寄存器 0x0003: 0~4) */
static const float s_div_table[5] = {
    1.0f, 10.0f, 100.0f, 1000.0f, 10000.0f
};

static void RS485_StartRx(void)
{
    HAL_UARTEx_ReceiveToIdle_DMA(&huart2, s_rx_dma_buf, RS485_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(huart2.hdmarx, DMA_IT_HT); // 关闭 DMA 半传输中断
}

void RS485_Modbus_Init(void)
{
    RS485_StartRx();
}

/* 标准 Modbus-RTU CRC16 (多项式 0xA001) */
uint16_t Modbus_CRC16(const uint8_t *buf, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++)
    {
        crc ^= buf[i];
        for (uint8_t j = 0; j < 8; j++)
        {
            if (crc & 0x0001)
                crc = (crc >> 1) ^ 0xA001;
            else
                crc >>= 1;
        }
    }
    return crc;
}

/* 发送 Modbus 读请求帧：读 0x0002 起连续 3 个寄存器 */
void RS485_Modbus_Request(void)
{
    uint8_t tx_buf[8];

    tx_buf[0] = MODBUS_SLAVE_ADDR;
    tx_buf[1] = MODBUS_FUNC_READ;
    tx_buf[2] = (uint8_t)(MODBUS_REG_START >> 8);
    tx_buf[3] = (uint8_t)(MODBUS_REG_START & 0xFF);
    tx_buf[4] = (uint8_t)(MODBUS_REG_COUNT >> 8);
    tx_buf[5] = (uint8_t)(MODBUS_REG_COUNT & 0xFF);

    uint16_t crc = Modbus_CRC16(tx_buf, 6);
    tx_buf[6] = (uint8_t)(crc & 0xFF);        // CRC 低字节在前
    tx_buf[7] = (uint8_t)((crc >> 8) & 0xFF); // CRC 高字节在后

    s_rx_done = 0;
    HAL_UART_Transmit(&huart2, tx_buf, 8, 100);
}

/* 解析返回帧：返回 1 成功，0 失败或尚未收到 */
uint8_t RS485_Modbus_Parse(PressureData_t *out_data)
{
    if (!s_rx_done || out_data == NULL)
        return 0;

    s_rx_done = 0;

    // 读 3 个寄存器的正常返回帧为 11 字节：地址(1)+功能码(1)+字节数0x06(1)+数据(6)+CRC(2)
    if (s_rx_len < 11)
        return 0;

    if (s_rx_frame[0] != MODBUS_SLAVE_ADDR ||
        s_rx_frame[1] != MODBUS_FUNC_READ  ||
        s_rx_frame[2] != 0x06)
    {
        return 0;
    }

    uint16_t calc_crc = Modbus_CRC16(s_rx_frame, 9);
    uint16_t recv_crc = (uint16_t)s_rx_frame[9] | ((uint16_t)s_rx_frame[10] << 8);
    if (calc_crc != recv_crc)
        return 0;

    uint16_t unit_code = ((uint16_t)s_rx_frame[3] << 8) | s_rx_frame[4];
    uint16_t decimals  = ((uint16_t)s_rx_frame[5] << 8) | s_rx_frame[6];
    int16_t  raw_val   = (int16_t)(((uint16_t)s_rx_frame[7] << 8) | s_rx_frame[8]);

    out_data->unit_code = unit_code;
    out_data->unit_str  = (unit_code < 24) ? s_unit_table[unit_code] : "Unknown";
    out_data->decimals  = decimals;
    out_data->raw_value = raw_val;
    out_data->value     = (decimals <= 4) ? ((float)raw_val / s_div_table[decimals]) : (float)raw_val;

    return 1;
}

/* USART2 空闲中断回调 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == USART2)
    {
        if (Size > 0 && Size <= RS485_RX_BUF_SIZE)
        {
            memcpy(s_rx_frame, s_rx_dma_buf, Size);
            s_rx_len  = Size;
            s_rx_done = 1;
        }
        RS485_StartRx();
    }
}

/* 串口错误回调（防止总线噪声导致 DMA 停止） */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        RS485_StartRx();
    }
}
