#include "sound_detect.h"
#include <math.h>
#include "led.h"
#include "debug_uart.h"
#include "app_config.h"

/*==================== 声音检测参数配置 ====================*/
/// <summary>声音存在判定的最小基准阈值（来自 app_config.h）。</summary>
static uint16_t detect_threshold = SOUND_DETECT_THRESHOLD;
/// <summary>RMS 一阶平滑滤波系数（来自 app_config.h）。</summary>
static const double filter_alpha = FILTER_ALPHA;

/*==================== 自适应门限参数 ====================*/
#if (APP_MODE == APP_MODE_SINGLE_CHANNEL)
/// <summary>单通道模式：噪声底上升时使用更慢的更新系数，避免把稳定窄带声源学成噪声。</summary>
#define SOUND_DETECT_NOISE_ALPHA_UP (0.006f)
/// <summary>单通道模式：噪声底下降时使用更快的更新系数，加快声源关闭后的恢复。</summary>
#define SOUND_DETECT_NOISE_ALPHA_DOWN (0.05f)
/// <summary>单通道模式：进入“有声”状态时噪声底放大倍率。</summary>
#define SOUND_DETECT_ON_RATIO (1.60f)
/// <summary>单通道模式：退出“有声”状态时噪声底放大倍率。</summary>
#define SOUND_DETECT_OFF_RATIO (1.20f)
/// <summary>单通道模式：进入“有声”状态时附加的固定偏移。</summary>
#define SOUND_DETECT_ON_OFFSET (4.0f)
/// <summary>单通道模式：退出“有声”状态时附加的固定偏移。</summary>
#define SOUND_DETECT_OFF_OFFSET (2.0f)
/// <summary>单通道模式：噪声底更新保护项与基准阈值的比例。</summary>
#define SOUND_DETECT_NOISE_GUARD_SCALE (0.25f)
/// <summary>单通道模式：仅在低于“开门限保留带”时允许更新噪声底。</summary>
#define SOUND_DETECT_NOISE_HOLD_RATIO (0.85f)
#else
/// <summary>多通道模式：噪声底上升更新系数。</summary>
#define SOUND_DETECT_NOISE_ALPHA_UP (0.015f)
/// <summary>多通道模式：噪声底下降更新系数。</summary>
#define SOUND_DETECT_NOISE_ALPHA_DOWN (0.03f)
/// <summary>进入“有声”状态时噪声底放大倍率。</summary>
#define SOUND_DETECT_ON_RATIO (1.85f)
/// <summary>退出“有声”状态时噪声底放大倍率。</summary>
#define SOUND_DETECT_OFF_RATIO (1.40f)
/// <summary>进入“有声”状态时附加的固定偏移。</summary>
#define SOUND_DETECT_ON_OFFSET (6.0f)
/// <summary>退出“有声”状态时附加的固定偏移。</summary>
#define SOUND_DETECT_OFF_OFFSET (3.0f)
/// <summary>多通道模式：噪声底更新保护项与基准阈值的比例。</summary>
#define SOUND_DETECT_NOISE_GUARD_SCALE (0.35f)
/// <summary>多通道模式：噪声底更新保持比例。</summary>
#define SOUND_DETECT_NOISE_HOLD_RATIO (1.0f)
#endif

/*==================== TDOA 联合判定参数 ====================*/
/// <summary>TDOA 可信度的最小有效门限。</summary>
#define SOUND_DETECT_TDOA_CONFIDENCE_MIN (1.10f)
/// <summary>连续低可信帧计数告警阈值（不直接强制关断门控）。</summary>
#define SOUND_DETECT_TDOA_BAD_FRAME_LIMIT (3U)
/// <summary>声音刚进入时的 TDOA 评估宽限帧数，避免启动阶段闭锁。</summary>
#define SOUND_DETECT_TDOA_GRACE_FRAMES (12U)

/*==================== 运行时状态量 ====================*/
/// <summary>当前声音存在状态（1=有声，0=无声）。</summary>
static uint8_t sound_present = 0U;
/// <summary>当前帧原始 RMS 幅值（四通道取最大）。</summary>
static uint16_t raw_amplitude = 0U;
/// <summary>当前帧滤波后 RMS 幅值。</summary>
static uint16_t filtered_amplitude = 0U;
/// <summary>当前估计的环境噪声底 RMS。</summary>
static float noise_floor_rms = 0.0f;
/// <summary>当前平滑后的 RMS 值。</summary>
static float filtered_rms = 0.0f;
/// <summary>RMS 滤波器是否已完成首次初始化。</summary>
static uint8_t rms_initialized = 0U;
/// <summary>连续低 TDOA 可信度帧计数。</summary>
static uint8_t low_confidence_streak = 0U;
/// <summary>当前连续“有声”帧计数，用于 TDOA 评估宽限。</summary>
static uint8_t sound_present_frame_count = 0U;

/*==================== 诊断统计 ====================*/
/// <summary>输入参数异常计数（空指针或 size=0）。</summary>
static uint32_t sound_detect_input_error_count = 0U;

/// <summary>
/// 计算采样缓冲区去直流后的均方根值（RMS）。
/// </summary>
/// <param name="buffer">输入采样缓冲区。</param>
/// <param name="size">采样点数量。</param>
/// <returns>去均值后的 RMS 值。</returns>
static float compute_centered_rms(const uint16_t *buffer, uint16_t size) {
    int64_t sum = 0;
    int64_t sum_sq = 0;

    for (uint16_t i = 0U; i < size; i++) {
        sum += (int64_t)buffer[i];
    }
    const int32_t mean = (int32_t)(sum / (int64_t)size);

    for (uint16_t i = 0U; i < size; i++) {
        const int32_t centered = (int32_t)buffer[i] - mean;
        sum_sq += (int64_t)centered * centered;
    }

    return sqrtf((float)sum_sq / (float)size);
}

/// <summary>
/// 返回四个浮点值中的最大值。
/// </summary>
/// <param name="a">候选值 a。</param>
/// <param name="b">候选值 b。</param>
/// <param name="c">候选值 c。</param>
/// <param name="d">候选值 d。</param>
/// <returns>四者中的最大值。</returns>
static float max4f(const float a, const float b, const float c, const float d) {
    float m = (a > b) ? a : b;
    if (c > m) m = c;
    if (d > m) m = d;
    return m;
}

/// <summary>
/// 初始化声音检测模块。
/// </summary>
void SoundDetect_Init(void) {
    // 每次初始化都从配置宏恢复基准阈值，避免运行期残留状态影响启动行为。
    detect_threshold = SOUND_DETECT_THRESHOLD;
    // 复位运行态并关闭指示灯，确保启动状态一致。
    sound_present = 0;
    raw_amplitude = 0;
    filtered_amplitude = 0;
    noise_floor_rms = 0.0f;
    filtered_rms = 0.0f;
    rms_initialized = 0U;
    low_confidence_streak = 0U;
    sound_present_frame_count = 0U;
    LED_Off();
    Debug_Print("SoundDetect init, threshold=%d\r\n", detect_threshold);
}

/// <summary>
/// 处理一帧 ADC 采样数据并更新声音存在状态。
/// </summary>
/// <param name="buffer">采样缓冲区指针。</param>
/// <param name="size">缓冲区样本数量。</param>
void SoundDetect_Process(const uint16_t *buffer, uint16_t size) {
    SoundDetect_ProcessMulti(buffer, buffer, buffer, buffer, size,
                             SOUND_DETECT_TDOA_CONFIDENCE_MIN, 1U);
}

/// <summary>
/// 处理四通道采样帧并联合 TDOA 可信度更新声音存在状态。
/// </summary>
/// <param name="ch0">通道 0 采样缓冲区。</param>
/// <param name="ch1">通道 1 采样缓冲区。</param>
/// <param name="ch2">通道 2 采样缓冲区。</param>
/// <param name="ch3">通道 3 采样缓冲区。</param>
/// <param name="size">每个通道的采样点数量。</param>
/// <param name="tdoa_confidence">当前帧 TDOA 可信度。</param>
/// <param name="tdoa_valid">当前帧 TDOA 是否有效。</param>
void SoundDetect_ProcessMulti(const uint16_t *ch0, const uint16_t *ch1,
                              const uint16_t *ch2, const uint16_t *ch3,
                              uint16_t size, float tdoa_confidence, uint8_t tdoa_valid) {
    // 输入无效时直接返回，避免空指针访问和无意义计算。
    if (ch0 == NULL || ch1 == NULL || ch2 == NULL || ch3 == NULL || size == 0U) {
        sound_detect_input_error_count++;
        return;
    }

    // 分别计算四个通道去直流后的 RMS，并取最大值作为当前帧能量表征。
    const float rms0 = compute_centered_rms(ch0, size);
    const float rms1 = compute_centered_rms(ch1, size);
    const float rms2 = compute_centered_rms(ch2, size);
    const float rms3 = compute_centered_rms(ch3, size);
    const float frame_rms = max4f(rms0, rms1, rms2, rms3);

    // 首帧用于初始化滤波器与噪声底；后续帧执行一阶平滑，抑制瞬时抖动。
    if (!rms_initialized) {
        filtered_rms = frame_rms;
        noise_floor_rms = frame_rms;
        rms_initialized = 1U;
    } else {
        filtered_rms = (float)(filter_alpha * filtered_rms + (1.0 - filter_alpha) * frame_rms);
    }

    raw_amplitude = lroundf(frame_rms);
    filtered_amplitude = lroundf(filtered_rms);

    // 仅在“无声且低能”条件下更新噪声底；单通道下进一步抑制窄带稳定声源对噪声底的污染。
    const float base_threshold = (float)detect_threshold;
    const float noise_update_guard = base_threshold * SOUND_DETECT_NOISE_GUARD_SCALE;
    const float noise_update_limit = noise_floor_rms * SOUND_DETECT_ON_RATIO + noise_update_guard;
    const float hold_limit = (noise_floor_rms * SOUND_DETECT_ON_RATIO + SOUND_DETECT_ON_OFFSET)
                             * SOUND_DETECT_NOISE_HOLD_RATIO;
    if (!sound_present && filtered_rms < noise_update_limit && filtered_rms < hold_limit) {
        const float noise_alpha = (filtered_rms >= noise_floor_rms)
                                  ? SOUND_DETECT_NOISE_ALPHA_UP
                                  : SOUND_DETECT_NOISE_ALPHA_DOWN;
        noise_floor_rms += noise_alpha * (filtered_rms - noise_floor_rms);
    }

    float threshold_on = noise_floor_rms * SOUND_DETECT_ON_RATIO + SOUND_DETECT_ON_OFFSET;
    float threshold_off = noise_floor_rms * SOUND_DETECT_OFF_RATIO + SOUND_DETECT_OFF_OFFSET;
    if (threshold_on < base_threshold) {
        threshold_on = base_threshold;
    }
    if (threshold_off < (base_threshold * 0.75f)) {
        threshold_off = base_threshold * 0.75f;
    }
    if (threshold_off >= threshold_on) {
        threshold_off = threshold_on * 0.85f;
    }

    // 依据滞回门限计算下一状态：上穿开门限进入有声，下穿关门限退出有声。
    uint8_t next_present = sound_present;
    if (!sound_present && filtered_rms >= threshold_on) {
        next_present = 1U;
    } else if (sound_present && filtered_rms <= threshold_off) {
        next_present = 0U;
    }

    if (next_present) {
        // TDOA 仅用于“有声状态质量评估”，不直接硬切断能量门控，避免闭锁。
        if (sound_present_frame_count < 255U) {
            sound_present_frame_count++;
        }

        if (sound_present_frame_count <= SOUND_DETECT_TDOA_GRACE_FRAMES) {
            low_confidence_streak = 0U;
        } else {
            if (!tdoa_valid || tdoa_confidence < SOUND_DETECT_TDOA_CONFIDENCE_MIN) {
                if (low_confidence_streak < 255U) {
                    low_confidence_streak++;
                }
                if (low_confidence_streak == SOUND_DETECT_TDOA_BAD_FRAME_LIMIT) {
                    Debug_Print("TDOA weak after grace, rms=%d nf=%d conf=%.2f\r\n",
                                filtered_amplitude, lroundf(noise_floor_rms), (double)tdoa_confidence);
                }
            } else {
                low_confidence_streak = 0U;
            }
        }
    } else {
        // 当前判定无声时清空 TDOA 质量统计，避免跨段误触发。
        low_confidence_streak = 0U;
        sound_present_frame_count = 0U;
    }

    // 仅在状态翻转时更新 LED 并打印日志，减少重复输出。
    if (next_present && !sound_present) {
        sound_present = 1U;
        LED_On();
        Debug_Print("Sound DETECTED! rms=%d nf=%d conf=%.2f\r\n",
                    filtered_amplitude, lroundf(noise_floor_rms), (double)tdoa_confidence);
    } else if (!next_present && sound_present) {
        sound_present = 0U;
        LED_Off();
        Debug_Print("Sound lost, rms=%d nf=%d conf=%.2f\r\n",
                    filtered_amplitude, lroundf(noise_floor_rms), (double)tdoa_confidence);
    }
}

/// <summary>
/// 获取当前是否检测到声音。
/// </summary>
/// <returns>1 表示有声音，0 表示无声音。</returns>
uint8_t SoundDetect_IsSoundPresent(void) {
    return sound_present;
}

/// <summary>
/// 动态更新声音检测阈值。
/// </summary>
/// <param name="threshold">新的检测阈值。</param>
void SoundDetect_SetThreshold(uint16_t threshold) {
    detect_threshold = threshold;
    Debug_Print("Threshold updated to %d\r\n", threshold);
}

/// <summary>
/// 获取最近一次处理得到的声音幅值。
/// </summary>
/// <returns>最近一次峰峰值幅值。</returns>
uint16_t SoundDetect_GetLastAmplitude(void) {
    return raw_amplitude;
}
