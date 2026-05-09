#ifndef SOUND_UI_SCREEN_H
#define SOUND_UI_SCREEN_H
#include <stdint.h>

/**
 * @brief 初始化 UI 屏幕（初始化 u8g2，清屏）
 */
void UI_Init(void);

/**
 * @brief 更新并绘制完整的方位图界面
 * @param angle      方向角（0~359°），0° 指向正右方，逆时针增加
 * @param distance   距离（单位 cm 或 m），若为负数表示不显示距离
 * @param valid      当前帧是否已有有效角度解
 * @param sound_present 当前是否检测到声音（用于区分“无声”和“正在解算”状态）
 */
void UI_UpdateDirection(float angle, float distance, uint8_t valid, uint8_t sound_present);
/**
 * @brief 清除屏幕并重绘背景（圆环、刻度等静态元素）
 */
void UI_RedrawBackground(void);
#endif //SOUND_UI_SCREEN_H
