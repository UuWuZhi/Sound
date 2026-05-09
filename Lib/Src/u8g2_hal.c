#include "u8g2_hal.h"

static uint8_t s_addr;

/* I2C发送回调函数 */
uint8_t u8x8_byte_stm32_hw_i2c(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr) {
    static uint8_t buffer[128]; // 缓冲区
    static uint8_t buf_idx;
    uint8_t *data;

    switch (msg) {
    case U8X8_MSG_BYTE_SEND:
        data = (uint8_t *)arg_ptr;
        while (arg_int--) {
            buffer[buf_idx++] = *data++;
        }
        break;
    case U8X8_MSG_BYTE_START_TRANSFER:
        buf_idx = 0; // 开始传输，清空缓冲区
        break;
    case U8X8_MSG_BYTE_END_TRANSFER:
        // 通过HAL库的I2C发送函数将缓冲区数据发出
        if (HAL_I2C_Master_Transmit(&hi2c1, s_addr, buffer, buf_idx, HAL_MAX_DELAY) != HAL_OK) {
            return 0; // 发送失败
        }
        break;
        // ... 可以处理其他消息，如 U8X8_MSG_BYTE_INIT, U8X8_MSG_BYTE_SET_DC 等
    default:
        break;
    }
    return 1;
}

/* 延时回调函数 */
uint8_t u8x8_gpio_and_delay_stm32(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr) {
    switch (msg) {
    case U8X8_MSG_DELAY_MILLI: // 毫秒延时
        HAL_Delay(arg_int);
        break;
    case U8X8_MSG_DELAY_10MICRO: // 10微秒延时，可以用简单的循环粗略实现
        for (uint32_t i = 0; i < arg_int * 10; i++) {
            __NOP();
        }
        break;
        // ... 可以处理其他延时和GPIO控制消息
    default:
        break;
    }
    return 1;
}
// 初始化 U8g2
void u8g2_Init(u8g2_t *u8g2, uint8_t addr) {
    s_addr = addr;
    u8g2_Setup_sh1106_i2c_128x64_noname_f(u8g2, U8G2_R0, u8x8_byte_stm32_hw_i2c, u8x8_gpio_and_delay_stm32);
    u8g2_InitDisplay(u8g2);
    u8g2_SetPowerSave(u8g2, 0);
    // u8g2_SetFont(u8g2, u8g2_font_menu);  // 设置默认字体（需要外部声明）
}

// 清屏并发送
void u8g2_ClearAndSend(u8g2_t *u8g2) {
    u8g2_ClearBuffer(u8g2);
    u8g2_SendBuffer(u8g2);
}