#include "debug_uart.h"
#include "usart.h"   // CubeMX 生成的 USART 句柄 extern UART_HandleTypeDef huart1
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#ifdef __GNUC__
#define PUTCHAR_PROTOTYPE int __io_putchar(int ch)
#else
#define PUTCHAR_PROTOTYPE int fputc(int ch, FILE *f)
#endif

/// <summary>
/// 标准输出底层重定向接口，将单字节发送到调试串口。
/// </summary>
/// <param name="ch">待发送字符。</param>
/// <returns>发送后的字符值。</returns>
PUTCHAR_PROTOTYPE
{
    // 通过 USART1 阻塞发送单个字符，供 printf 重定向使用。
    HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

/// <summary>
/// 初始化调试串口模块。
/// </summary>
void Debug_Init(void) {
    // USART1 已在 CubeMX 中初始化，这里留空或加一条输出
}

/// <summary>
/// 格式化并输出调试日志到串口。
/// </summary>
/// <param name="fmt">printf 风格格式字符串。</param>
void Debug_Print(const char *fmt, ...) {
    char buffer[128];
    va_list args;

    // 先格式化到本地缓冲区，再统一输出，避免重复串口发送开销。
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    // 复用 printf 重定向链路发送日志。
    printf("%s", buffer);
}
