#include "led.h"
#include "gpio.h"   // CubeMX 生成的 GPIO 初始化

/// <summary>
/// 点亮工作指示灯。
/// </summary>
void LED_On(void) {
    HAL_GPIO_WritePin(WorkingLED_GPIO_Port, WorkingLED_Pin, GPIO_PIN_RESET);  // 根据实际高有效或低有效修改
}

/// <summary>
/// 熄灭工作指示灯。
/// </summary>
void LED_Off(void) {
    HAL_GPIO_WritePin(WorkingLED_GPIO_Port, WorkingLED_Pin, GPIO_PIN_SET);
}

/// <summary>
/// 翻转工作指示灯当前状态。
/// </summary>
void LED_Toggle(void) {
    HAL_GPIO_TogglePin(WorkingLED_GPIO_Port, WorkingLED_Pin);
}

/// <summary>
/// 初始化 LED 模块并设置初始状态。
/// </summary>
void LED_Init(void) {
    // CubeMX 已经配置了 GPIO 为输出，这里只需要确保初始状态
    LED_Off();
}

