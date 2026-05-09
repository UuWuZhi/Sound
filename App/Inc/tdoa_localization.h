#ifndef SOUND_TDOA_LOCALIZATION_H
#define SOUND_TDOA_LOCALIZATION_H

#include <stdint.h>

/**
 * @brief 初始化 TDOA 定位模块
 * @note  初始化参数直接读取 app_config.h 中的 TDOA 相关宏配置。
 */
void TDOA_Init(void);

/**
 * @brief 根据四通道麦克风数据计算声源方位角（0～360°）
 * @note  具体几何模型由 app_config.h 中 TDOA_GEOMETRY_MODEL 决定。
 * @param ch0  PA1 通道时域数据（通常作为参考通道）
 * @param ch1  PA2 通道时域数据
 * @param ch2  PA3 通道时域数据
 * @param ch3  PA4 通道时域数据（正三角形顶点模型下会被忽略）
 * @param angle 输出角度（度），若定位无效则置 -1.0f
 * @return 1 表示角度有效，0 表示无效（信号太弱或时延异常）
 */
uint8_t TDOA_GetAngle(const uint16_t *ch0, const uint16_t *ch1,
                      const uint16_t *ch2, const uint16_t *ch3,
                      float *angle);
float TDOA_GetLastConfidence(void);
uint8_t TDOA_GetLastSolveValid(void);

/// <summary>
/// 基于单通道 ADC 数据估算声源距离（单位：米）。
/// </summary>
/// <param name="ch_ref">参考通道时域数据（建议使用与标定一致的通道）。</param>
/// <param name="distance_m">输出距离（米）。</param>
/// <returns>成功返回 1，失败返回 0。</returns>
uint8_t TDOA_GetDistance(const uint16_t *ch_ref, float *distance_m);

/// <summary>
/// 重置测距 RMS 一阶低通滤波器状态。
/// </summary>
void TDOA_ResetDistanceFilter(void);

#endif //SOUND_TDOA_LOCALIZATION_H
