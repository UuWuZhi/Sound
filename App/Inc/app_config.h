#ifndef SOUND_CONFIG_H
#define SOUND_CONFIG_H

/*==================== 系统基础配置 ====================*/
/* ADC 采样缓冲区大小（必须为偶数，建议 256~1024） */
#define ADC_BUFFER_SIZE 1024

/* 调试串口使能（1=开启，0=关闭） */
#define DEBUG_UART_ENABLE 1

/*==================== 声音检测配置 ====================*/
/* 声音检测阈值【需要修改为实际值】 */
#define SOUND_DETECT_THRESHOLD 200

/* 声音检测一阶滤波系数（0<alpha<1） */
#define FILTER_ALPHA 0.7f

/*==================== TDOA 定位配置 ====================*/
/* 麦克风阵列半径（米）【需要修改为实际值】 */
#define MIC_ARRAY_RADIUS (0.05f)

/* 声速（米/秒） */
#define SOUND_SPEED (340.0f)

/* ADC 采样率（Hz）【需要修改为实际值】 */
#define ADC_SAMPLING_RATE (176000.0f)

/* FFT 点数（当前定点 TDOA 实现固定为 512） */
#define TDOA_FFT_SIZE 512
#if (TDOA_FFT_SIZE != 512)
#error "TDOA_FFT_SIZE must remain 512 for the current fixed q15 CFFT pipeline."
#endif

/* GCC-PHAT 频点有效性判定：最小幅值门限与最小有效频点比例（0~1） */
#define TDOA_GCC_PHAT_MAG_MIN (1)
#define TDOA_GCC_PHAT_MIN_VALID_BIN_RATIO (0.20f)

/* TDOA 最大时延动态计算裕量（采样点） */
#define TDOA_TAU_DYNAMIC_MARGIN_SAMPLES (2U)

/* 距离估计标定点数量 */
#define TDOA_DISTANCE_CALIB_POINTS (9U)

/* 距离估计 RMS 一阶滤波系数（0<alpha<1） */
#define TDOA_DISTANCE_FILTER_ALPHA (0.35f)

/* TDOA 定点运算常量 */
#define TDOA_SUPPORTED_FFT_LEN 512U
#define TDOA_Q15_SHIFT 4U
#define Q15_FRAC_BITS 15U

/* 麦克风几何模型定义 */
#define TDOA_GEOMETRY_TRIANGLE_CENTER 0U
#define TDOA_GEOMETRY_TRIANGLE_VERTICES 1U
#define TDOA_GEOMETRY_SQUARE_VERTICES 2U

/* 当前几何模型选择 */
#define TDOA_GEOMETRY_MODEL TDOA_GEOMETRY_TRIANGLE_VERTICES

/*==================== 角度滤波配置 ====================*/
/* main_task 使用的一阶低通滤波系数（0<alpha<1） */
#define ANGLE_FILTER_ALPHA 0.4f

#endif //SOUND_CONFIG_H
