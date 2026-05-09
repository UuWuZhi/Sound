#ifndef SOUND_CONFIG_H
#define SOUND_CONFIG_H

/*==================== 系统基础配置 ====================*/
/// <summary>ADC 采样缓冲区大小。</summary>
/// <range>必须为偶数，建议 256~1024。</range>
/// <effect>影响 DMA 中断频率、频谱分辨率与实时性；缓冲区越大，计算窗口更稳定但响应更慢。</effect>
/// <when>当出现丢样、CPU 占用过高，或希望提高频域稳定性时调整。</when>
/// <priority>中</priority>
#define ADC_BUFFER_SIZE 1024

/// <summary>调试串口开关。</summary>
/// <range>0 或 1（1=开启，0=关闭）。</range>
/// <effect>开启后可输出调试信息，便于排障；关闭可减少串口开销与日志干扰。</effect>
/// <when>联调、定位问题时开启；量产或性能测试时关闭。</when>
/// <priority>低</priority>
#define DEBUG_UART_ENABLE 1

/*==================== 应用模式配置 ====================*/
#define APP_MODE_TDOA 0U
#define APP_MODE_SINGLE_CHANNEL 1U

/// <summary>当前应用模式选择。</summary>
/// <range>APP_MODE_TDOA 或 APP_MODE_SINGLE_CHANNEL。</range>
/// <effect>决定是否启用 TDOA 定位链路；会直接改变算法路径与系统负载。</effect>
/// <when>根据产品功能需求（是否需要声源方向/定位）调整。</when>
/// <priority>高</priority>
#define APP_MODE APP_MODE_SINGLE_CHANNEL
#if (APP_MODE != APP_MODE_TDOA) && (APP_MODE != APP_MODE_SINGLE_CHANNEL)
#error "Invalid APP_MODE in app_config.h"
#endif

/*==================== 声音检测配置 ====================*/
/// <summary>声音检测阈值（需按现场噪声与麦克风增益标定）。</summary>
/// <range>大于等于 0；建议通过实测噪声底与目标声压差值确定。</range>
/// <effect>阈值越低越灵敏但更易误触发；阈值越高误报更少但可能漏检。</effect>
/// <when>更换麦克风、前端增益、安装环境或噪声场景变化时必须调整。</when>
/// <priority>高</priority>
#define SOUND_DETECT_THRESHOLD 3

/// <summary>声音检测一阶滤波系数。</summary>
/// <range>0&lt;alpha&lt;1，常用 0.3~0.9。</range>
/// <effect>alpha 越大响应越快但抖动更明显；alpha 越小更平滑但延迟更大。</effect>
/// <when>检测结果抖动大或响应速度不满足需求时调整。</when>
/// <priority>中</priority>
#define FILTER_ALPHA 0.7f

/*==================== TDOA 定位配置 ====================*/
/// <summary>ch0（直角顶点）到 ch1（37°顶点）的距离（米）。</summary>
/// <range>大于 0；当前模型固定为 0.08。</range>
/// <effect>用于 TDOA 角度解算几何矩阵，设置错误会造成方向估计系统偏差。</effect>
/// <when>麦克风布局变更时必须同步调整。</when>
/// <priority>高</priority>
#define TDOA_MIC_CH0_CH1_DISTANCE_M (0.08f)

/// <summary>ch0（直角顶点）到 ch2（53°顶点）的距离（米）。</summary>
/// <range>大于 0；当前模型固定为 0.06。</range>
/// <effect>用于 TDOA 角度解算几何矩阵，设置错误会造成方向估计系统偏差。</effect>
/// <when>麦克风布局变更时必须同步调整。</when>
/// <priority>高</priority>
#define TDOA_MIC_CH0_CH2_DISTANCE_M (0.06f)

/// <summary>ch1（37°顶点）到 ch2（53°顶点）的距离（米）。</summary>
/// <range>大于 0；当前模型固定为 0.10。</range>
/// <effect>用于计算最大时延窗口上限，设置错误会导致边界时延截断或噪声引入。</effect>
/// <when>麦克风布局变更时必须同步调整。</when>
/// <priority>高</priority>
#define TDOA_MIC_CH1_CH2_DISTANCE_M (0.10f)

/// <summary>声速常量（米/秒）。</summary>
/// <range>常温可取 330~350，默认 340。</range>
/// <effect>用于时延到距离/角度换算，偏差会引入整体估计误差。</effect>
/// <when>温度变化较大或需要高精度定位时按环境温度修正。</when>
/// <priority>中</priority>
#define SOUND_SPEED (340.0f)

/// <summary>ADC 采样率（Hz）。</summary>
/// <range>大于 0；需与 ADC/DMA 实际配置一致，且满足目标频段采样需求。</range>
/// <effect>影响时延分辨率、可分析频段与 CPU 负载；配置不一致会导致算法尺度错误。</effect>
/// <when>修改时钟树、ADC 配置或目标频段时调整。</when>
/// <priority>高</priority>
#define ADC_SAMPLING_RATE (176500.0f)

/* FFT 点数（当前定点 TDOA 实现固定为 512） */
#define TDOA_FFT_SIZE 512
#if (TDOA_FFT_SIZE != 512)
#error "TDOA_FFT_SIZE must remain 512 for the current fixed q15 CFFT pipeline."
#endif

/// <summary>GCC-PHAT 最小幅值门限。</summary>
/// <range>正整数，常用 1~100（与输入量级相关）。</range>
/// <effect>门限越高，抗噪能力更强但可用频点减少；过低会引入噪声频点。</effect>
/// <when>低信噪比下误判较多，或有效频点过少导致不稳定时调整。</when>
/// <priority>中</priority>
#define TDOA_GCC_PHAT_MAG_MIN (1)

/// <summary>GCC-PHAT 最小有效频点比例。</summary>
/// <range>0~1，常用 0.10~0.40。</range>
/// <effect>比例越高结果更稳健但通过率更低；比例越低更易输出但风险更高。</effect>
/// <when>定位结果跳变明显或有效帧过少时调整。</when>
/// <priority>中</priority>
#define TDOA_GCC_PHAT_MIN_VALID_BIN_RATIO (0.01f)

/// <summary>TDOA 最大时延动态计算裕量（采样点）。</summary>
/// <range>非负整数，常用 0~8。</range>
/// <effect>增大可提高对几何误差/时钟抖动的容忍度，但可能引入更多伪峰。</effect>
/// <when>边界角度漏检或峰值截断时增大；噪声伪峰增多时减小。</when>
/// <priority>中</priority>
#define TDOA_TAU_DYNAMIC_MARGIN_SAMPLES (2U)

/// <summary>距离估计标定点数量。</summary>
/// <range>正整数，建议不少于 5，常用 7~15。</range>
/// <effect>点数越多拟合更稳健但标定成本更高；点数过少会降低距离映射精度。</effect>
/// <when>距离估计误差较大或更换硬件声学结构后重新标定时调整。</when>
/// <priority>中</priority>
#define TDOA_DISTANCE_CALIB_POINTS (9U)

/// <summary>距离估计 RMS 一阶滤波系数。</summary>
/// <range>0&lt;alpha&lt;1，常用 0.2~0.6。</range>
/// <effect>alpha 越大距离输出更灵敏但波动更大；越小更平滑但滞后更明显。</effect>
/// <when>距离显示跳动明显或响应速度不足时调整。</when>
/// <priority>中</priority>
#define TDOA_DISTANCE_FILTER_ALPHA (0.35f)

/* TDOA 定点运算常量 */
#define TDOA_SUPPORTED_FFT_LEN 512U
#define TDOA_Q15_SHIFT 4U
#define Q15_FRAC_BITS 15U

/*==================== 角度滤波配置 ====================*/
/// <summary>角度输出一阶低通滤波系数。</summary>
/// <range>0&lt;alpha&lt;1，常用 0.2~0.7。</range>
/// <effect>alpha 越大角度跟随更快但抖动更明显；越小更平滑但动态响应变慢。</effect>
/// <when>角度显示抖动或跟随迟缓时调整。</when>
/// <priority>中</priority>
#define ANGLE_FILTER_ALPHA 0.4f

#endif //SOUND_CONFIG_H
