#include "tdoa_localization.h"
#include "app_config.h"
#include "arm_math.h"
#include "arm_const_structs.h"
#include <math.h>

#if (TDOA_FFT_SIZE != 512)
#error "TDOA_FFT_SIZE must be 512 for arm_cfft_sR_q15_len512."
#endif

static float array_radius_m;
static float sound_speed_m_s;
static float sample_rate_hz;
static uint16_t fft_size;
static uint16_t tau_max_samples;
static uint32_t tdoa_error_count;
static float tdoa_last_confidence = 0.0f;
static uint8_t tdoa_last_solve_valid = 0U;

static const arm_cfft_instance_q15 *cfft_instance = NULL;

// 复数 FFT 缓冲区（实部/虚部交错），大小由 TDOA_SUPPORTED_FFT_LEN 定义
static q15_t fft_buffer_a[2U * TDOA_SUPPORTED_FFT_LEN];
static q15_t fft_buffer_b[2U * TDOA_SUPPORTED_FFT_LEN];

static uint8_t tdoa_initialized = 0;

// 示例标定表：请使用实测数据替换以获得更高精度
static const float tdoa_distance_calib_dist_m[TDOA_DISTANCE_CALIB_POINTS] = {
    1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 4.5f, 5.0f
};
static const float tdoa_distance_calib_rms[TDOA_DISTANCE_CALIB_POINTS] = {
    950.0f, 760.0f, 620.0f, 520.0f, 440.0f, 375.0f, 320.0f, 275.0f, 240.0f
};

static float distance_rms_filtered = 0.0f;
static uint8_t distance_filter_initialized = 0U;

/// <summary>
/// 将 32 位整数饱和裁剪到 q15_t 范围。
/// </summary>
/// <param name="x">输入值。</param>
/// <returns>裁剪后的 q15_t 值。</returns>
static inline q15_t sat_q15(const int32_t x) {
    if (x > Q15_MAX) return (q15_t)Q15_MAX;
    if (x < Q15_MIN) return (q15_t)Q15_MIN;
    return (q15_t)x;
}

/// <summary>
/// 计算输入 ADC 序列去直流后的 RMS 幅值。
/// </summary>
/// <param name="src">输入 ADC 数据。</param>
/// <param name="len">样本点数。</param>
/// <returns>RMS 幅值。</returns>
static float compute_centered_rms(const uint16_t *src, const uint16_t len) {
    int32_t sum = 0;
    for (uint16_t i = 0U; i < len; i++) {
        sum += (int32_t)src[i];
    }

    const float mean = (float)sum / (float)len;
    float sq_sum = 0.0f;
    for (uint16_t i = 0U; i < len; i++) {
        const float centered = (float)src[i] - mean;
        sq_sum += centered * centered;
    }

    return sqrtf(sq_sum / (float)len);
}

/// <summary>
/// 对 RMS 幅值执行一阶低通滤波，抑制测距抖动。
/// </summary>
/// <param name="rms_now">当前 RMS 幅值。</param>
/// <returns>滤波后的 RMS 幅值。</returns>
static float filter_distance_rms(const float rms_now) {
    if (!distance_filter_initialized) {
        distance_rms_filtered = rms_now;
        distance_filter_initialized = 1U;
        return rms_now;
    }

    distance_rms_filtered = TDOA_DISTANCE_FILTER_ALPHA * distance_rms_filtered
                            + (1.0f - TDOA_DISTANCE_FILTER_ALPHA) * rms_now;
    return distance_rms_filtered;
}

/// <summary>
/// 根据标定表将 RMS 幅值映射为距离（线性插值）。
/// </summary>
/// <param name="rms">输入 RMS 幅值。</param>
/// <returns>距离（米），失败返回 -1。</returns>
static float map_distance_from_rms(const float rms) {
    if (rms >= tdoa_distance_calib_rms[0]) {
        return tdoa_distance_calib_dist_m[0];
    }

    if (rms <= tdoa_distance_calib_rms[TDOA_DISTANCE_CALIB_POINTS - 1U]) {
        return tdoa_distance_calib_dist_m[TDOA_DISTANCE_CALIB_POINTS - 1U];
    }

    for (uint16_t i = 0U; i < (TDOA_DISTANCE_CALIB_POINTS - 1U); i++) {
        const float rms_hi = tdoa_distance_calib_rms[i];
        const float rms_lo = tdoa_distance_calib_rms[i + 1U];
        if (rms <= rms_hi && rms >= rms_lo) {
            const float ratio = (rms - rms_lo) / (rms_hi - rms_lo);
            return tdoa_distance_calib_dist_m[i + 1U]
                   + ratio * (tdoa_distance_calib_dist_m[i] - tdoa_distance_calib_dist_m[i + 1U]);
        }
    }

    return -1.0f;
}

/// <summary>
/// 将 ADC 实数序列转换为 q15 复数格式并执行去直流处理。
/// </summary>
/// <param name="src">输入 ADC 数据。</param>
/// <param name="dst">输出复数缓冲区（实部/虚部交错）。</param>
/// <param name="len">样本点数。</param>
static void pack_adc_to_q15_complex(const uint16_t *src, q15_t *dst, const uint16_t len) {
    int32_t sum = 0;
    for (uint16_t i = 0U; i < len; i++) {
        sum += (int32_t)src[i];
    }
    const int32_t mean = sum / (int32_t)len;

    for (uint16_t i = 0U; i < len; i++) {
        const int32_t centered = (((int32_t)src[i] - mean) << TDOA_Q15_SHIFT);
        dst[2U * i] = sat_q15(centered);
        dst[2U * i + 1U] = 0;
    }
}

/// <summary>
/// 使用定点 GCC-PHAT 估计信号相对参考信号的时延（采样点）。
/// </summary>
/// <param name="sig">待估计信号。</param>
/// <param name="ref">参考信号。</param>
/// <param name="valid">输出有效标志，1 表示成功，0 表示失败。</param>
/// <returns>估计时延（采样点）。</returns>
static int16_t gcc_phat_delay_q15(const uint16_t *sig, const uint16_t *ref, uint8_t *valid,
                                  float *confidence) {
    if (sig == NULL || ref == NULL || valid == NULL || fft_size == 0U) {
        tdoa_error_count++;
        if (valid != NULL) {
            *valid = 0U;
        }
        if (confidence != NULL) {
            *confidence = 0.0f;
        }
        return 0;
    }

    *valid = 1U;
    if (confidence != NULL) {
        *confidence = 0.0f;
    }

    pack_adc_to_q15_complex(sig, fft_buffer_a, fft_size);
    pack_adc_to_q15_complex(ref, fft_buffer_b, fft_size);

    arm_cfft_q15(cfft_instance, fft_buffer_a, 0, 1);
    arm_cfft_q15(cfft_instance, fft_buffer_b, 0, 1);

    uint16_t valid_bins = 0U;
    uint16_t min_valid_bins = (uint16_t)ceilf((float)fft_size * TDOA_GCC_PHAT_MIN_VALID_BIN_RATIO);
    if (min_valid_bins == 0U) {
        min_valid_bins = 1U;
    }

    for (uint16_t k = 0U; k < fft_size; k++) {
        const uint16_t idx = (uint16_t)(2U * k);
        const int32_t a_re = fft_buffer_a[idx];
        const int32_t a_im = fft_buffer_a[idx + 1U];
        const int32_t b_re = fft_buffer_b[idx];
        const int32_t b_im = fft_buffer_b[idx + 1U];

        // X1 * conj(X0)
        const int32_t re = (a_re * b_re + a_im * b_im) >> Q15_FRAC_BITS;
        const int32_t im = (a_im * b_re - a_re * b_im) >> Q15_FRAC_BITS;

        const int32_t abs_re = (re >= 0) ? re : -re;
        const int32_t abs_im = (im >= 0) ? im : -im;
        const int32_t mag = (abs_re > abs_im) ? abs_re : abs_im;

        if (mag <= TDOA_GCC_PHAT_MAG_MIN) {
            fft_buffer_a[idx] = 0;
            fft_buffer_a[idx + 1U] = 0;
            continue;
        }

        fft_buffer_a[idx] = sat_q15((re << (Q15_FRAC_BITS - 1)) / mag);
        fft_buffer_a[idx + 1U] = sat_q15((im << (Q15_FRAC_BITS - 1)) / mag);
        valid_bins++;
    }

    if (valid_bins < min_valid_bins) {
        *valid = 0U;
        tdoa_error_count++;
        if (confidence != NULL) {
            *confidence = 0.0f;
        }
        return 0;
    }

    arm_cfft_q15(cfft_instance, fft_buffer_a, 1, 1);

    int32_t best_val = INT32_MIN;
    int32_t best_idx = 0;

    const uint16_t half_len = (uint16_t)(fft_size / 2U);
    const uint16_t win = (tau_max_samples < half_len) ? tau_max_samples : (uint16_t)(half_len - 1U);

    for (uint16_t n = 0U; n <= win; n++) {
        const int32_t v = fft_buffer_a[2U * n];
        if (v > best_val) {
            best_val = v;
            best_idx = (int32_t)n;
        }
    }

    const uint16_t start_neg = (uint16_t)(fft_size - win);
    for (uint16_t n = start_neg; n < fft_size; n++) {
        const int32_t v = fft_buffer_a[2U * n];
        if (v > best_val) {
            best_val = v;
            best_idx = (int32_t)n;
        }
    }

    if (best_idx > (int32_t)half_len) {
        best_idx -= (int32_t)fft_size;
    }

    if (best_idx > (int32_t)tau_max_samples) best_idx = (int32_t)tau_max_samples;
    if (best_idx < -(int32_t)tau_max_samples) best_idx = -(int32_t)tau_max_samples;

    if (confidence != NULL) {
        int32_t second_val = INT32_MIN;
        for (uint16_t n = 0U; n <= win; n++) {
            const int32_t lag = (int32_t)n;
            const int32_t d_lag = lag - best_idx;
            if (d_lag >= -1 && d_lag <= 1) {
                continue;
            }
            const int32_t v = fft_buffer_a[2U * n];
            if (v > second_val) {
                second_val = v;
            }
        }

        const uint16_t start_neg = (uint16_t)(fft_size - win);
        for (uint16_t n = start_neg; n < fft_size; n++) {
            const int32_t lag = (int32_t)n - (int32_t)fft_size;
            const int32_t d_lag = lag - best_idx;
            if (d_lag >= -1 && d_lag <= 1) {
                continue;
            }
            const int32_t v = fft_buffer_a[2U * n];
            if (v > second_val) {
                second_val = v;
            }
        }

        float peak_ratio = 1.0f;
        if (second_val > 0) {
            peak_ratio = (float)best_val / (float)second_val;
            if (peak_ratio < 1.0f) {
                peak_ratio = 1.0f;
            }
        }
        *confidence = peak_ratio * ((float)valid_bins / (float)fft_size);
    }

    return (int16_t)best_idx;
}

/// <summary>
/// 根据线性方程组 A*u=b 进行最小二乘求解并输出方位角（0~360 度）。
/// </summary>
/// <param name="A">几何矩阵，每行为一个 TDOA 观测对应的坐标差分。</param>
/// <param name="b">观测向量（单位：米）。</param>
/// <param name="rows">观测方程个数。</param>
/// <returns>方位角（度），失败时返回 -1。</returns>
static float solve_angle_from_rows(const float A[][2], const float *b, const uint8_t rows) {
    float AtA[2][2] = {{0.0f, 0.0f}, {0.0f, 0.0f}};
    float Atb[2] = {0.0f, 0.0f};
    for (uint8_t i = 0U; i < rows; i++) {
        AtA[0][0] += A[i][0] * A[i][0];
        AtA[0][1] += A[i][0] * A[i][1];
        AtA[1][0] += A[i][1] * A[i][0];
        AtA[1][1] += A[i][1] * A[i][1];
        Atb[0] += A[i][0] * b[i];
        Atb[1] += A[i][1] * b[i];
    }
    const float det = AtA[0][0] * AtA[1][1] - AtA[0][1] * AtA[1][0];
    if (fabsf(det) < 1e-6f) return -1.0f;
    const float inv00 = AtA[1][1] / det;
    const float inv01 = -AtA[0][1] / det;
    const float inv10 = -AtA[1][0] / det;
    const float inv11 = AtA[0][0] / det;
    float cos_theta = inv00 * Atb[0] + inv01 * Atb[1];
    float sin_theta = inv10 * Atb[0] + inv11 * Atb[1];
    const float norm = sqrtf(cos_theta * cos_theta + sin_theta * sin_theta);
    if (norm > 1e-6f) {
        cos_theta /= norm;
        sin_theta /= norm;
    }
    float ang_rad = atan2f(sin_theta, cos_theta);
    if (ang_rad < 0) ang_rad += 2.0f * PI;
    return ang_rad * 180.0f / PI;
}

/// <summary>
/// 正三角形顶点 + 中心模型角度解算（PA1=中心，PA2~PA4=顶点）。
/// </summary>
/// <param name="tau1">PA2 相对 PA1 的时延（秒）。</param>
/// <param name="tau2">PA3 相对 PA1 的时延（秒）。</param>
/// <param name="tau3">PA4 相对 PA1 的时延（秒）。</param>
/// <param name="R">阵列半径（米）。</param>
/// <param name="c">声速（米/秒）。</param>
/// <returns>方位角（度），失败时返回 -1。</returns>
static float compute_angle_triangle_center(const float tau1, const float tau2, const float tau3,
                                           const float R, const float c) {
    // 正三角形三顶点坐标（0°,120°,240°），中心点为参考通道
    const float A[3][2] = {
        {R, 0.0f},
        {-0.5f * R, 0.8660254f * R},
        {-0.5f * R, -0.8660254f * R}
    };
    const float b[3] = {c * tau1, c * tau2, c * tau3};
    return solve_angle_from_rows(A, b, 3U);
}

/// <summary>
/// 正三角形顶点模型角度解算（PA1~PA3 为顶点，PA1 为参考通道）。
/// </summary>
/// <param name="tau21">PA2 相对 PA1 的时延（秒）。</param>
/// <param name="tau31">PA3 相对 PA1 的时延（秒）。</param>
/// <param name="R">阵列半径（米）。</param>
/// <param name="c">声速（米/秒）。</param>
/// <returns>方位角（度），失败时返回 -1。</returns>
static float compute_angle_triangle_vertices(const float tau21, const float tau31,
                                             const float R, const float c) {
    // 正三角形三顶点坐标（0°,120°,240°），使用顶点 1（PA1）作为参考
    const float x1 = R;
    const float y1 = 0.0f;
    const float x2 = -0.5f * R;
    const float y2 = 0.8660254f * R;
    const float x3 = -0.5f * R;
    const float y3 = -0.8660254f * R;

    const float A[2][2] = {
        {x2 - x1, y2 - y1},
        {x3 - x1, y3 - y1}
    };
    const float b[2] = {c * tau21, c * tau31};
    return solve_angle_from_rows(A, b, 2U);
}

/// <summary>
/// 正方形顶点模型角度解算（PA1~PA4 为顶点，PA1 为参考通道）。
/// </summary>
/// <param name="tau21">PA2 相对 PA1 的时延（秒）。</param>
/// <param name="tau31">PA3 相对 PA1 的时延（秒）。</param>
/// <param name="tau41">PA4 相对 PA1 的时延（秒）。</param>
/// <param name="R">阵列半径（米）。</param>
/// <param name="c">声速（米/秒）。</param>
/// <returns>方位角（度），失败时返回 -1。</returns>
static float compute_angle_square_vertices(const float tau21, const float tau31, const float tau41,
                                           const float R, const float c) {
    // 正方形四顶点坐标（0°,90°,180°,270°），使用顶点 1（PA1）作为参考
    const float x1 = R;
    const float y1 = 0.0f;
    const float x2 = 0.0f;
    const float y2 = R;
    const float x3 = -R;
    const float y3 = 0.0f;
    const float x4 = 0.0f;
    const float y4 = -R;

    const float A[3][2] = {
        {x2 - x1, y2 - y1},
        {x3 - x1, y3 - y1},
        {x4 - x1, y4 - y1}
    };
    const float b[3] = {c * tau21, c * tau31, c * tau41};
    return solve_angle_from_rows(A, b, 3U);
}

/// <summary>
/// 初始化 TDOA 定位模块与 FFT 相关状态（配置来自 app_config.h）。
/// </summary>
void TDOA_Init(void) {
    float max_baseline_m = 0.0f;
    uint16_t tau_dynamic = 0U;

    array_radius_m = MIC_ARRAY_RADIUS;
    sound_speed_m_s = SOUND_SPEED;
    sample_rate_hz = ADC_SAMPLING_RATE;
    fft_size = TDOA_FFT_SIZE;
    tdoa_error_count = 0U;
    tdoa_last_confidence = 0.0f;
    tdoa_last_solve_valid = 0U;

#if (TDOA_GEOMETRY_MODEL == TDOA_GEOMETRY_TRIANGLE_CENTER)
    max_baseline_m = array_radius_m;
#elif (TDOA_GEOMETRY_MODEL == TDOA_GEOMETRY_TRIANGLE_VERTICES)
    max_baseline_m = 1.7320508f * array_radius_m;  // sqrt(3) * R
#elif (TDOA_GEOMETRY_MODEL == TDOA_GEOMETRY_SQUARE_VERTICES)
    max_baseline_m = 2.0f * array_radius_m;
#else
    max_baseline_m = array_radius_m;
#endif

    if (sound_speed_m_s > 1e-6f && sample_rate_hz > 1e-6f && max_baseline_m > 0.0f) {
        tau_dynamic = (uint16_t)ceilf((max_baseline_m / sound_speed_m_s) * sample_rate_hz);
    }
    tau_max_samples = (uint16_t)(tau_dynamic + TDOA_TAU_DYNAMIC_MARGIN_SAMPLES);

    if (tau_max_samples == 0U) {
        tau_max_samples = 1U;
    }
    if (tau_max_samples >= (fft_size / 2U)) {
        tau_max_samples = (uint16_t)((fft_size / 2U) - 1U);
    }

    cfft_instance = &arm_cfft_sR_q15_len512;
    tdoa_initialized = 1U;
}

/// <summary>
/// 重置测距滤波状态，使下一帧 RMS 作为滤波初值。
/// </summary>
void TDOA_ResetDistanceFilter(void) {
    distance_rms_filtered = 0.0f;
    distance_filter_initialized = 0U;
}

/// <summary>
/// 基于四通道输入估计声源方位角。
/// </summary>
/// <param name="ch0">参考通道数据。</param>
/// <param name="ch1">通道 1 数据。</param>
/// <param name="ch2">通道 2 数据。</param>
/// <param name="ch3">通道 3 数据。</param>
/// <param name="angle">输出角度（度）。</param>
/// <returns>成功返回 1，失败返回 0。</returns>
uint8_t TDOA_GetAngle(const uint16_t *ch0, const uint16_t *ch1,
                      const uint16_t *ch2, const uint16_t *ch3,
                      float *angle) {
    tdoa_last_solve_valid = 0U;
    tdoa_last_confidence = 0.0f;

    if (!tdoa_initialized || cfft_instance == NULL || angle == NULL ||
        ch0 == NULL || ch1 == NULL || ch2 == NULL ||
#if (TDOA_GEOMETRY_MODEL != TDOA_GEOMETRY_TRIANGLE_VERTICES)
        ch3 == NULL ||
#endif
        sample_rate_hz <= 1e-6f) {
        tdoa_error_count++;
        return 0;
    }

#if (TDOA_GEOMETRY_MODEL == TDOA_GEOMETRY_TRIANGLE_CENTER)
    uint8_t v1, v2, v3;
    float c1 = 0.0f, c2 = 0.0f, c3 = 0.0f;
    const int16_t d1_samp = gcc_phat_delay_q15(ch1, ch0, &v1, &c1);
    const int16_t d2_samp = gcc_phat_delay_q15(ch2, ch0, &v2, &c2);
    const int16_t d3_samp = gcc_phat_delay_q15(ch3, ch0, &v3, &c3);
    if (!v1 || !v2 || !v3) {
        *angle = -1.0f;
        return 0;
    }
    const float tau1 = ((float)d1_samp) / sample_rate_hz;
    const float tau2 = ((float)d2_samp) / sample_rate_hz;
    const float tau3 = ((float)d3_samp) / sample_rate_hz;
    const float ang = compute_angle_triangle_center(tau1, tau2, tau3, array_radius_m, sound_speed_m_s);
    tdoa_last_confidence = c1;
    if (c2 < tdoa_last_confidence) tdoa_last_confidence = c2;
    if (c3 < tdoa_last_confidence) tdoa_last_confidence = c3;
#elif (TDOA_GEOMETRY_MODEL == TDOA_GEOMETRY_TRIANGLE_VERTICES)
    uint8_t v21, v31;
    float c21 = 0.0f, c31 = 0.0f;
    const int16_t d21_samp = gcc_phat_delay_q15(ch1, ch0, &v21, &c21);
    const int16_t d31_samp = gcc_phat_delay_q15(ch2, ch0, &v31, &c31);
    (void)ch3;
    if (!v21 || !v31) {
        *angle = -1.0f;
        return 0;
    }
    const float tau21 = ((float)d21_samp) / sample_rate_hz;
    const float tau31 = ((float)d31_samp) / sample_rate_hz;
    const float ang = compute_angle_triangle_vertices(tau21, tau31, array_radius_m, sound_speed_m_s);
    tdoa_last_confidence = (c21 < c31) ? c21 : c31;
#elif (TDOA_GEOMETRY_MODEL == TDOA_GEOMETRY_SQUARE_VERTICES)
    uint8_t v21, v31, v41;
    float c21 = 0.0f, c31 = 0.0f, c41 = 0.0f;
    const int16_t d21_samp = gcc_phat_delay_q15(ch1, ch0, &v21, &c21);
    const int16_t d31_samp = gcc_phat_delay_q15(ch2, ch0, &v31, &c31);
    const int16_t d41_samp = gcc_phat_delay_q15(ch3, ch0, &v41, &c41);
    if (!v21 || !v31 || !v41) {
        *angle = -1.0f;
        return 0;
    }
    const float tau21 = ((float)d21_samp) / sample_rate_hz;
    const float tau31 = ((float)d31_samp) / sample_rate_hz;
    const float tau41 = ((float)d41_samp) / sample_rate_hz;
    const float ang = compute_angle_square_vertices(tau21, tau31, tau41, array_radius_m, sound_speed_m_s);
    tdoa_last_confidence = c21;
    if (c31 < tdoa_last_confidence) tdoa_last_confidence = c31;
    if (c41 < tdoa_last_confidence) tdoa_last_confidence = c41;
#else
#error "Invalid TDOA_GEOMETRY_MODEL in app_config.h"
#endif

    if (ang < 0) {
        *angle = -1.0f;
        return 0;
    }
    *angle = ang;
    tdoa_last_solve_valid = 1U;
    return 1;
}

float TDOA_GetLastConfidence(void) {
    return tdoa_last_confidence;
}

uint8_t TDOA_GetLastSolveValid(void) {
    return tdoa_last_solve_valid;
}

/// <summary>
/// 基于参考通道幅值估算声源距离（单位：米）。
/// </summary>
/// <param name="ch_ref">参考通道时域数据。</param>
/// <param name="distance_m">输出距离（米）。</param>
/// <returns>成功返回 1，失败返回 0。</returns>
uint8_t TDOA_GetDistance(const uint16_t *ch_ref, float *distance_m) {
    if (!tdoa_initialized || ch_ref == NULL || distance_m == NULL || fft_size == 0U) {
        return 0;
    }

    const float rms_now = compute_centered_rms(ch_ref, fft_size);
    if (rms_now <= 1e-6f) {
        *distance_m = -1.0f;
        return 0;
    }

    const float rms_filtered = filter_distance_rms(rms_now);
    const float dist = map_distance_from_rms(rms_filtered);
    if (dist < 0.0f) {
        *distance_m = -1.0f;
        return 0;
    }

    *distance_m = dist;
    return 1;
}
