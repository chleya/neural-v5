/**
 * v5-Lambda Adaptor 头文件
 */

#ifndef V5_ADAPTOR_H
#define V5_ADAPTOR_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量
 * ============================================================================ */

#define LAMBDA_THRESHOLD_DEFAULT    0.10f
#define ADAPTOR_LEARN_SAMPLES      2000
#define ADAPTOR_STDEV_MULT         3.0f
#define ADAPTOR_MIN_DELTA          0.02f

/* ============================================================================
 * 类型定义
 * ============================================================================ */

/**
 * 自适应阶段
 */
typedef enum {
    ADAPTOR_PHASE_LEARNING = 0,   // 学习阶段
    ADAPTOR_PHASE_LOCKED = 1,     // 锁定阶段
    ADAPTOR_PHASE_WARNING = 2     // 警告阶段
} Adaptor_Phase_t;

/**
 * Lambda_Adaptor_t - 自适应偏置结构体
 */
typedef struct {
    float running_mean;       // 滑动均值 (本底)
    float running_stdev;      // 标准差 (噪声幅度)
    float m2;                // 方差累计 (Welford算法)
    uint32_t samples;        // 采样数
    
    float adaptive_delta;    // 自适应δ
    float deviation;          // 偏离度
    
    uint8_t phase;          // 当前阶段
    uint8_t is_locked;      // 是否已锁定
} Lambda_Adaptor_t;

/**
 * 统计结构体
 */
typedef struct {
    uint32_t samples;
    uint8_t phase;
    float baseline;          // 本底均值
    float stdev;            // 标准差
    float adaptive_delta;    // 自适应δ
    float deviation;         // 偏离度
    uint8_t progress;       // 学习进度
} Lambda_Adaptor_Stats_t;

/* ============================================================================
 * 函数声明
 * ============================================================================ */

/**
 * 初始化自适应模块
 */
void v5_adaptor_init(void);

/**
 * 更新自适应状态 (Welford算法)
 *
 * @param lambda: 当前λ值
 */
void v5_adaptor_update(float lambda);

/**
 * 自适应模块主循环
 *
 * @param lambda: 当前λ值
 * @return: 自适应后的δ
 */
float v5_adaptor_tick(float lambda);

/**
 * 获取自适应δ
 */
float v5_adaptor_get_delta(void);

/**
 * 获取当前阶段
 */
uint8_t v5_adaptor_get_phase(void);

/**
 * 是否已锁定
 */
uint8_t v5_adaptor_is_locked(void);

/**
 * 获取偏离度
 */
float v5_adaptor_get_deviation(void);

/**
 * 获取本底值 (学习到的均值)
 */
float v5_adaptor_get_baseline(void);

/**
 * 获取标准差
 */
float v5_adaptor_get_stdev(void);

/**
 * 重置自适应模块
 */
void v5_adaptor_reset(void);

/**
 * 获取已运行时间
 */
uint32_t v5_adaptor_elapsed_ms(void);

/**
 * 获取学习进度
 */
uint8_t v5_adaptor_progress_percent(void);

/**
 * 打印状态
 */
void v5_adaptor_print_status(void);

/**
 * 获取统计
 */
void v5_adaptor_get_stats(Lambda_Adaptor_Stats_t *stats);

/**
 * 解释当前状态的物理意义
 */
void v5_adaptor_explain(void);

#ifdef __cplusplus
}
#endif

#endif // V5_ADAPTOR_H
