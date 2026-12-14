#include "st7789.h"
#include "lcd_font.h"
#include "spi.h"

/* 引脚控制宏（对应 CubeMX 生成的宏定义） */
#define LCD_CS_LOW()    HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_RESET)
#define LCD_CS_HIGH()   HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_SET)
#define LCD_DC_CMD()    HAL_GPIO_WritePin(LCD_DC_GPIO_Port, LCD_DC_Pin, GPIO_PIN_RESET)
#define LCD_DC_DATA()   HAL_GPIO_WritePin(LCD_DC_GPIO_Port, LCD_DC_Pin, GPIO_PIN_SET)
#define LCD_RST_LOW()   HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_RESET)
#define LCD_RST_HIGH()  HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_SET)

/* DMA 块传输缓冲区：4 行全宽像素 (320 * 4 * 2 = 2560 字节) */
#define DMA_BUF_PIXELS  (320U * 4U)
static uint8_t dma_tx_buf[DMA_BUF_PIXELS * 2U];
static volatile uint8_t spi_dma_busy = 0;

/* HAL SPI DMA 发送完成回调 */
void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi)
{
    if (hspi->Instance == SPI1)
    {
        spi_dma_busy = 0;
    }
}

void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *hspi)
{
    if (hspi->Instance == SPI1)
    {
        spi_dma_busy = 0;
    }
}

static void ST7789_WaitDMA(void)
{
    while (spi_dma_busy || (HAL_SPI_GetState(&hspi1) != HAL_SPI_STATE_READY))
    {
    }
}

static void ST7789_WriteCmd(uint8_t cmd)
{
    ST7789_WaitDMA();
    LCD_CS_LOW();
    LCD_DC_CMD();
    HAL_SPI_Transmit(&hspi1, &cmd, 1, 100);
    LCD_CS_HIGH();
}

static void ST7789_WriteDataBytes(const uint8_t *data, uint16_t len)
{
    ST7789_WaitDMA();
    LCD_CS_LOW();
    LCD_DC_DATA();
    HAL_SPI_Transmit(&hspi1, (uint8_t *)data, len, 100);
    LCD_CS_HIGH();
}

static void ST7789_WriteDataByte(uint8_t data)
{
    ST7789_WriteDataBytes(&data, 1);
}

static void ST7789_WriteDataDMA(const uint8_t *data, uint16_t len)
{
    ST7789_WaitDMA();
    LCD_CS_LOW();
    LCD_DC_DATA();
    spi_dma_busy = 1;
    if (HAL_SPI_Transmit_DMA(&hspi1, (uint8_t *)data, len) != HAL_OK)
    {
        spi_dma_busy = 0;
        HAL_SPI_Transmit(&hspi1, (uint8_t *)data, len, 100);
    }
    else
    {
        ST7789_WaitDMA();
    }
    LCD_CS_HIGH();
}

static void ST7789_SetAddressWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint8_t buf[4];

    ST7789_WriteCmd(0x2A); /* CASET */
    buf[0] = (uint8_t)(x0 >> 8);
    buf[1] = (uint8_t)(x0 & 0xFFU);
    buf[2] = (uint8_t)(x1 >> 8);
    buf[3] = (uint8_t)(x1 & 0xFFU);
    ST7789_WriteDataBytes(buf, 4);

    ST7789_WriteCmd(0x2B); /* RASET */
    buf[0] = (uint8_t)(y0 >> 8);
    buf[1] = (uint8_t)(y0 & 0xFFU);
    buf[2] = (uint8_t)(y1 >> 8);
    buf[3] = (uint8_t)(y1 & 0xFFU);
    ST7789_WriteDataBytes(buf, 4);

    ST7789_WriteCmd(0x2C); /* RAMWR */
}

void ST7789_Backlight(uint8_t on)
{
    HAL_GPIO_WritePin(LCD_BL_GPIO_Port, LCD_BL_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void ST7789_Init(void)
{
    ST7789_Backlight(0);

    /* 硬件复位 */
    LCD_CS_HIGH();
    LCD_RST_HIGH();
    HAL_Delay(10);
    LCD_RST_LOW();
    HAL_Delay(20);
    LCD_RST_HIGH();
    HAL_Delay(120);

    /* 退出睡眠 */
    ST7789_WriteCmd(0x11);
    HAL_Delay(120);

    /* 内存访问控制（屏幕方向） */
    ST7789_WriteCmd(0x36);
#if (ST7789_ROTATION == 0)
    ST7789_WriteDataByte(0x00);
#elif (ST7789_ROTATION == 1)
    ST7789_WriteDataByte(0x70);
#elif (ST7789_ROTATION == 2)
    ST7789_WriteDataByte(0xC0);
#else
    ST7789_WriteDataByte(0xA0);
#endif

    /* 16-bit RGB565 */
    ST7789_WriteCmd(0x3A);
    ST7789_WriteDataByte(0x05);

    /* Porch 设置 */
    {
        const uint8_t porch[] = {0x0C, 0x0C, 0x00, 0x33, 0x33};
        ST7789_WriteCmd(0xB2);
        ST7789_WriteDataBytes(porch, sizeof(porch));
    }

    /* Gate Control */
    ST7789_WriteCmd(0xB7);
    ST7789_WriteDataByte(0x35);

    /* VCOM 设置 */
    ST7789_WriteCmd(0xBB);
    ST7789_WriteDataByte(0x19);

    /* LCM Control */
    ST7789_WriteCmd(0xC0);
    ST7789_WriteDataByte(0x2C);

    /* VDV and VRH Command Enable */
    ST7789_WriteCmd(0xC2);
    ST7789_WriteDataByte(0x01);

    /* VRH Set */
    ST7789_WriteCmd(0xC3);
    ST7789_WriteDataByte(0x12);

    /* VDV Set */
    ST7789_WriteCmd(0xC4);
    ST7789_WriteDataByte(0x20);

    /* Frame Rate Control (60Hz) */
    ST7789_WriteCmd(0xC6);
    ST7789_WriteDataByte(0x0F);

    /* Power Control 1 */
    {
        const uint8_t pwr[] = {0xA4, 0xA1};
        ST7789_WriteCmd(0xD0);
        ST7789_WriteDataBytes(pwr, sizeof(pwr));
    }

    /* 正极性 Gamma */
    {
        const uint8_t pvgam[] = {
            0xD0, 0x04, 0x0D, 0x11, 0x13, 0x2B, 0x3F,
            0x54, 0x4C, 0x18, 0x0D, 0x0B, 0x1F, 0x23
        };
        ST7789_WriteCmd(0xE0);
        ST7789_WriteDataBytes(pvgam, sizeof(pvgam));
    }

    /* 负极性 Gamma */
    {
        const uint8_t nvgam[] = {
            0xD0, 0x04, 0x0C, 0x11, 0x13, 0x2C, 0x3F,
            0x44, 0x51, 0x2F, 0x1F, 0x1F, 0x20, 0x23
        };
        ST7789_WriteCmd(0xE1);
        ST7789_WriteDataBytes(nvgam, sizeof(nvgam));
    }

    /* IPS 屏幕必须开启反色，否则颜色异常 */
    ST7789_WriteCmd(0x21);

    /* 开启显示 */
    ST7789_WriteCmd(0x29);
    HAL_Delay(20);
}

void ST7789_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (w == 0 || h == 0 || x >= ST7789_WIDTH || y >= ST7789_HEIGHT)
    {
        return;
    }
    if ((x + w) > ST7789_WIDTH)
    {
        w = ST7789_WIDTH - x;
    }
    if ((y + h) > ST7789_HEIGHT)
    {
        h = ST7789_HEIGHT - y;
    }

    ST7789_SetAddressWindow(x, y, (uint16_t)(x + w - 1U), (uint16_t)(y + h - 1U));

    uint32_t total_pixels = (uint32_t)w * (uint32_t)h;
    uint32_t chunk_pixels = (total_pixels < DMA_BUF_PIXELS) ? total_pixels : DMA_BUF_PIXELS;
    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFFU);

    for (uint32_t i = 0; i < chunk_pixels; i++)
    {
        dma_tx_buf[i * 2U]      = hi;
        dma_tx_buf[i * 2U + 1U] = lo;
    }

    while (total_pixels > 0)
    {
        uint32_t send_pixels = (total_pixels < chunk_pixels) ? total_pixels : chunk_pixels;
        ST7789_WriteDataDMA(dma_tx_buf, (uint16_t)(send_pixels * 2U));
        total_pixels -= send_pixels;
    }
}

void ST7789_FillScreen(uint16_t color)
{
    ST7789_FillRect(0, 0, ST7789_WIDTH, ST7789_HEIGHT, color);
}

void ST7789_DrawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= ST7789_WIDTH || y >= ST7789_HEIGHT)
    {
        return;
    }
    uint8_t data[2] = {(uint8_t)(color >> 8), (uint8_t)(color & 0xFFU)};
    ST7789_SetAddressWindow(x, y, x, y);
    ST7789_WriteDataBytes(data, 2);
}

void ST7789_DrawHLine(uint16_t x, uint16_t y, uint16_t w, uint16_t color)
{
    ST7789_FillRect(x, y, w, 1, color);
}

void ST7789_DrawVLine(uint16_t x, uint16_t y, uint16_t h, uint16_t color)
{
    ST7789_FillRect(x, y, 1, h, color);
}

void ST7789_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (w == 0 || h == 0)
    {
        return;
    }
    ST7789_DrawHLine(x, y, w, color);
    ST7789_DrawHLine(x, (uint16_t)(y + h - 1U), w, color);
    ST7789_DrawVLine(x, y, h, color);
    ST7789_DrawVLine((uint16_t)(x + w - 1U), y, h, color);
}

void ST7789_FillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color)
{
    if (r <= 0)
    {
        return;
    }
    for (int16_t dy = -r; dy <= r; dy++)
    {
        int16_t py = y0 + dy;
        if (py < 0 || py >= (int16_t)ST7789_HEIGHT)
        {
            continue;
        }
        int16_t dx_max = 0;
        while ((dx_max + 1) * (dx_max + 1) + dy * dy <= r * r)
        {
            dx_max++;
        }
        int16_t px0 = x0 - dx_max;
        int16_t px1 = x0 + dx_max;
        if (px0 < 0) px0 = 0;
        if (px1 >= (int16_t)ST7789_WIDTH) px1 = (int16_t)ST7789_WIDTH - 1;
        if (px1 >= px0)
        {
            ST7789_FillRect((uint16_t)px0, (uint16_t)py, (uint16_t)(px1 - px0 + 1), 1, color);
        }
    }
}

void ST7789_DrawChar(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg, uint8_t scale)
{
    if (scale == 0)
    {
        scale = 1;
    }
    if (scale > 3)
    {
        scale = 3;
    }

    uint16_t cw = (uint16_t)(LCD_FONT_WIDTH * scale);
    uint16_t ch_h = (uint16_t)(LCD_FONT_HEIGHT * scale);

    if ((x + cw) > ST7789_WIDTH || (y + ch_h) > ST7789_HEIGHT)
    {
        return;
    }

    const uint8_t *glyph = LCD_Font_GetGlyph(ch);
    uint8_t fg_hi = (uint8_t)(fg >> 8);
    uint8_t fg_lo = (uint8_t)(fg & 0xFFU);
    uint8_t bg_hi = (uint8_t)(bg >> 8);
    uint8_t bg_lo = (uint8_t)(bg & 0xFFU);

    /* 最大支持 scale=3 -> 24*48 = 1152 像素 <= DMA_BUF_PIXELS (1280) */
    uint32_t idx = 0;
    for (uint8_t row = 0; row < LCD_FONT_HEIGHT; row++)
    {
        uint8_t bits = glyph[row];
        for (uint8_t sy = 0; sy < scale; sy++)
        {
            for (uint8_t col = 0; col < LCD_FONT_WIDTH; col++)
            {
                uint8_t is_fg = (bits & (0x80U >> col)) ? 1U : 0U;
                uint8_t hi = is_fg ? fg_hi : bg_hi;
                uint8_t lo = is_fg ? fg_lo : bg_lo;
                for (uint8_t sx = 0; sx < scale; sx++)
                {
                    dma_tx_buf[idx++] = hi;
                    dma_tx_buf[idx++] = lo;
                }
            }
        }
    }

    ST7789_SetAddressWindow(x, y, (uint16_t)(x + cw - 1U), (uint16_t)(y + ch_h - 1U));
    ST7789_WriteDataDMA(dma_tx_buf, (uint16_t)idx);
}

void ST7789_DrawString(uint16_t x, uint16_t y, const char *str, uint16_t fg, uint16_t bg, uint8_t scale)
{
    if (str == NULL)
    {
        return;
    }
    if (scale == 0)
    {
        scale = 1;
    }
    uint16_t step_x = (uint16_t)(LCD_FONT_WIDTH * scale);
    uint16_t cur_x = x;

    while (*str != '\0')
    {
        if ((cur_x + step_x) > ST7789_WIDTH)
        {
            break;
        }
        ST7789_DrawChar(cur_x, y, *str, fg, bg, scale);
        cur_x = (uint16_t)(cur_x + step_x);
        str++;
    }
}
