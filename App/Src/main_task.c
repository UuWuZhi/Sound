// main_task.c
#include "main_task.h"
#include "app_config.h"
#include "led.h"
#include "debug_uart.h"
#include "sound_detect.h"
#include "ui_screen.h"
#include "tdoa_localization.h"
#include "stm32f1xx_hal.h"
#include <math.h>

/*==============================================================================
 * 全局变量（供其它模块，如 main.c 中的回调使用）
 *============================================================================*/
uint16_t adc_buffer[ADC_BUFFER_SIZE];

/*==============================================================================
 * 静态变量（仅本文件内部使用）
 *============================================================================*/
#define TDOA_BLOCK_COUNT 2U
#define DEG_TO_RAD (0.01745329251994329577f)
#define RAD_TO_DEG (57.295779513082320876f)
#define TWO_PI_F (6.2831853071795864769f)

typedef struct {
    uint16_t ch0[TDOA_FFT_SIZE];
    uint16_t ch1[TDOA_FFT_SIZE];
    uint16_t ch2[TDOA_FFT_SIZE];
    uint16_t ch3[TDOA_FFT_SIZE];
} TdoaBlock;

// 双缓冲块：中断端写入完整块，主循环端仅消费已完成块
static TdoaBlock tdoa_blocks[TDOA_BLOCK_COUNT];

// 当前已填充的样本数（0 ~ TDOA_FFT_SIZE-1）
static uint16_t sample_idx = 0;

// 双缓冲读写状态（在中断和主循环间共享）
static volatile uint8_t tdoa_write_block = 0U;
static volatile uint8_t tdoa_read_block = 0U;
static volatile uint8_t tdoa_ready_blocks = 0U;
static volatile uint32_t tdoa_input_error_count = 0U;
static volatile uint32_t tdoa_drop_block_count = 0U;

// 角度相关变量
static float current_angle = 0.0f;       // 当前显示角度（已滤波）
static float filtered_angle_x = 1.0f;    // 圆域滤波向量 x
static float filtered_angle_y = 0.0f;    // 圆域滤波向量 y
static uint8_t angle_filter_initialized = 0U;
static uint8_t angle_valid = 0;           // 角度是否有效
static float last_distance = -1.0f;       // 距离（cm），<0 表示当前无效
static uint8_t sound_present_for_ui = 0U; // 最近一帧声音存在状态（供 UI 提示）

/*==============================================================================
 * 函数：将新到达的 ADC 数据解交织并填充通道缓冲区
 * 参数：buffer -> 交错存储的 ADC 原始数据（4通道交替）
 *       size  -> 缓冲区中 uint16_t 的个数
 *============================================================================*/
void TDOA_OnNewData(const uint16_t *buffer, uint16_t size) {
    if (buffer == NULL || size < 4U) {
        tdoa_input_error_count++;
        return;
    }
    if ((size % 4U) != 0U) {
        tdoa_input_error_count++;
    }

    // 遍历本次传输的所有采样点（每次 DMA 完成中断可能包含一个或多个完整循环）
    for (uint16_t i = 0; i < size; i += 4) {
        if ((tdoa_ready_blocks >= TDOA_BLOCK_COUNT) && (sample_idx == 0U)) {
            // 双缓冲都未被消费，丢弃本次剩余数据避免覆盖未处理块
            tdoa_drop_block_count++;
            break;
        }

        // 确保不会越界（当剩余点数不足4时提前退出）
        if (i + 3 >= size) break;

        // 如果还未收集满一个 FFT 块，则继续填充
        if (sample_idx < TDOA_FFT_SIZE) {
            tdoa_blocks[tdoa_write_block].ch0[sample_idx] = buffer[i];     // PA1
            tdoa_blocks[tdoa_write_block].ch1[sample_idx] = buffer[i + 1U]; // PA2
            tdoa_blocks[tdoa_write_block].ch2[sample_idx] = buffer[i + 2U]; // PA3
            tdoa_blocks[tdoa_write_block].ch3[sample_idx] = buffer[i + 3U]; // PA4
            sample_idx++;
        }

        // 当收集满一个完整 FFT 块时，将块入队
        if (sample_idx >= TDOA_FFT_SIZE) {
            if (tdoa_ready_blocks < TDOA_BLOCK_COUNT) {
                tdoa_ready_blocks++;
                tdoa_write_block ^= 1U;
            }
            sample_idx = 0;
        }
    }
}

/*==============================================================================
 * 函数：执行实际的 TDOA 计算（从主循环中调用）
 *============================================================================*/
static void ProcessTdoa(const TdoaBlock *block) {
    if (block == NULL) return;

#if (APP_MODE == APP_MODE_SINGLE_CHANNEL)
    SoundDetect_Process(block->ch0, TDOA_FFT_SIZE);
    angle_valid = 0U;
    last_distance = -1.0f;
    sound_present_for_ui = SoundDetect_IsSoundPresent();
#else
    // 1. 融合多通道 RMS、噪声底和上一次 TDOA 置信度，更新门控状态
    SoundDetect_ProcessMulti(block->ch0, block->ch1, block->ch2, block->ch3, TDOA_FFT_SIZE,
                             TDOA_GetLastConfidence(), TDOA_GetLastSolveValid());
    sound_present_for_ui = SoundDetect_IsSoundPresent();

    // 2. 若有有效声音信号，则计算方位角
    if (sound_present_for_ui) {
        float raw_angle;
        uint8_t ok = TDOA_GetAngle(block->ch0, block->ch1, block->ch2, &raw_angle);
        if (ok) {
            const float raw_rad = raw_angle * DEG_TO_RAD;
            const float raw_x = cosf(raw_rad);
            const float raw_y = sinf(raw_rad);

            if (!angle_filter_initialized) {
                filtered_angle_x = raw_x;
                filtered_angle_y = raw_y;
                angle_filter_initialized = 1U;
            } else {
                filtered_angle_x = ANGLE_FILTER_ALPHA * filtered_angle_x
                                   + (1.0f - ANGLE_FILTER_ALPHA) * raw_x;
                filtered_angle_y = ANGLE_FILTER_ALPHA * filtered_angle_y
                                   + (1.0f - ANGLE_FILTER_ALPHA) * raw_y;
            }

            const float vec_norm = sqrtf(filtered_angle_x * filtered_angle_x
                                         + filtered_angle_y * filtered_angle_y);
            if (vec_norm > 1e-6f) {
                filtered_angle_x /= vec_norm;
                filtered_angle_y /= vec_norm;
            }

            float filtered_rad = atan2f(filtered_angle_y, filtered_angle_x);
            if (filtered_rad < 0.0f) filtered_rad += TWO_PI_F;
            current_angle = filtered_rad * RAD_TO_DEG;
            angle_valid = 1U;

            float distance_m = -1.0f;
            if (TDOA_GetDistance(block->ch0, &distance_m) && distance_m >= 0.0f) {
                last_distance = distance_m * 100.0f;
            } else {
                last_distance = -1.0f;
            }
        } else {
            angle_valid = 0;
            last_distance = -1.0f;
        }
    } else {
        angle_valid = 0;
        last_distance = -1.0f;
        TDOA_ResetDistanceFilter();
    }
#endif
}

/*==============================================================================
 * 函数：初始化所有子系统
 *============================================================================*/
void mainTaskInit(void) {
    // 初始化 LED 和调试串口
    LED_Init();
    Debug_Init();

    // 初始化声音检测模块（阈值取自 app_config.h）
    SoundDetect_Init();

    // 初始化 UI 屏幕
    UI_Init();

    // 初始化 TDOA 定位算法
#if (APP_MODE == APP_MODE_TDOA)
    TDOA_Init();
#endif
    sample_idx = 0U;
    tdoa_write_block = 0U;
    tdoa_read_block = 0U;
    tdoa_ready_blocks = 0U;
    tdoa_input_error_count = 0U;
    tdoa_drop_block_count = 0U;
    angle_filter_initialized = 0U;
    current_angle = 0.0f;
    angle_valid = 0U;
    last_distance = -1.0f;
    sound_present_for_ui = 0U;
#if (APP_MODE == APP_MODE_TDOA)
    TDOA_ResetDistanceFilter();
#endif

    // 启动 ADC 的 DMA 循环采集（假设 hadc1 已在 CubeMX 中配置）
    extern ADC_HandleTypeDef hadc1;
    HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adc_buffer, ADC_BUFFER_SIZE);

    Debug_Print("System initialized.\r\n");
}

/*==============================================================================
 * 函数：主循环任务（在 main() 的 while(1) 中反复调用）
 *============================================================================*/
void mainTaskLoop(void) {
    static uint32_t last_display = 0;
    const uint32_t now = HAL_GetTick();
    uint8_t block_idx = 0;

    // 优先处理所有已就绪块，降低处理滞后
    while (1) {
        uint8_t has_block = 0U;
        __disable_irq();
        if (tdoa_ready_blocks > 0U) {
            block_idx = tdoa_read_block;
            tdoa_read_block ^= 1U;
            tdoa_ready_blocks--;
            has_block = 1U;
        }
        __enable_irq();

        if (!has_block) break;
        ProcessTdoa(&tdoa_blocks[block_idx]);
    }

    // 每 100ms 刷新一次屏幕（10Hz），避免刷新过快造成视觉闪烁
    if (now - last_display > 100) {
        last_display = now;
        UI_UpdateDirection(current_angle, last_distance, angle_valid, sound_present_for_ui);
    }

}
