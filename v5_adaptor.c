/**
 * v5-Lambda Adaptor - 自适应偏置模块
 * ================================
 * 文件: v5_adaptor.c
 * 版本: v1.0
 * 日期: 2026-02-12
 *
 * 核心理念: 物理鸿沟的自适应学习
 *
 * 算法: Welford递推标准差 (在线算法)
 *
 * 物理意义:
 * - 均值: 身体"静止位置"
 * - 标准差: 身体"呼吸幅度"
 * - 自适应δ: 包容99.7%物理底噪
 *
 * 启动流程:
 * T+0ms: 上电，开始学习
 * T+2000ms: 锁定自适应δ
 * T+2000ms+: 开始正式控制
 */

#include "v5_adaptor.h"
#include <math.h>

/* ============================================================================
 * 配置
 * ============================================================================ */

#define ADAPTOR_SAMPLE_RATE_HZ   500    // 500Hz采样 (2ms周期)
#define ADAPTOR_LEARN_SAMPLES    2000   // 学习2000样本 = 4秒
#define ADAPTOR_LEARN_TIME_MS    4000   // 学习时间 = 4秒
#define ADAPTOR_STDEV_MULT      3.0f   // 3σ原则 (99.7%包容)
#define ADAPTOR_MIN_DELTA       0.02f   // 最小δ

/* ============================================================================
 * 状态
 * ============================================================================ */

static Lambda_Adaptor_t g_adaptor;
static uint8_t g_initialized = 0;
static uint32_t g_start_time;

/* ============================================================================
 * Welford在线算法 (计算均值和方差)
 * ============================================================================ */

/**
 * v5_adaptor_init - 初始化自适应模块
 */
void v5_adaptor_init(void)
{
    memset(&g_adaptor, 0, sizeof(Lambda_Adaptor_t));
    
    g_adaptor.running_mean = 0.0f;
    g_adaptor.m2 = 0.0f;           // 方差累计
    g_adaptor.samples = 0;
    g_adaptor.adaptive_delta = LAMBDA_THRESHOLD_DEFAULT;
    g_adaptor.is_locked = 0;
    g_adaptor.phase = ADAPTOR_PHASE_LEARNING;
    
    g_start_time = HAL_GetTick();
    g_initialized = 1;
}

/**
 * v5_adaptor_update - 更新自适应状态 (Welford算法)
 *
 * Welford在线算法优点:
 * - 数值稳定 (避免大数吃小数)
 * - 单次遍历 (适合嵌入式)
 * - 精确到浮点精度
 *
 * @param lambda: 当前λ值
 */
void v5_adaptor_update(float lambda)
{
    if (!g_initialized) return;
    
    g_adaptor.samples++;
    
    float last_mean = g_adaptor.running_mean;
    
    // 更新均值
    g_adaptor.running_mean += (lambda - last_mean) / g_adaptor.samples;
    
    // 更新方差 (M2)
    float delta = lambda - last_mean;
    g_adaptor.m2 += delta * (lambda - g_adaptor.running_mean);
    
    // 计算标准差
    float variance = 0.0f;
    if (g_adaptor.samples > 1) {
        variance = g_adaptor.m2 / (g_adaptor.samples - 1);
    }
    g_adaptor.running_stdev = sqrtf(variance);
    
    /* =============================================================
     * 学习阶段: 计算自适应δ
     * ============================================================= */
    
    if (g_adaptor.samples <= ADAPTOR_LEARN_SAMPLES) {
        // 学习阶段: 更新自适应δ
        g_adaptor.adaptive_delta = g_adaptor.running_mean + 
                                   ADAPTOR_STDEV_MULT * g_adaptor.running_stdev;
        
        // 确保最小值
        if (g_adaptor.adaptive_delta < ADAPTOR_MIN_DELTA) {
            g_adaptor.adaptive_delta = ADAPTOR_MIN_DELTA;
        }
        
        g_adaptor.phase = ADAPTOR_PHASE_LEARNING;
    }
    else {
        // 锁定阶段: 保持δ不变, 开始计算偏离度
        g_adaptor.phase = ADAPTOR_PHASE_LOCKED;
        
        // 计算偏离度 (相对于学习到的本底)
        g_adaptor.deviation = lambda - g_adaptor.running_mean;
    }
}

/**
 * v5_adaptor_tick - 自适应模块主循环
 *
 * @param lambda: 当前λ值
 * @return: 自适应后的δ
 */
float v5_adaptor_tick(float lambda)
{
    // 更新
    v5_adaptor_update(lambda);
    
    // 返回当前δ
    return g_adaptor_get_delta();
}

/**
 * v5_adaptor_get_delta - 获取自适应δ
 */
float v5_adaptor_get_delta(void)
{
    return g_adaptor.adaptive_delta;
}

/**
 * v5_adaptor_get_phase - 获取当前阶段
 */
uint8_t v5_adaptor_get_phase(void)
{
    return g_adaptor.phase;
}

/**
 * v5_adaptor_is_locked - 是否已锁定
 */
uint8_t v5_adaptor_is_locked(void)
{
    return g_adaptor.is_locked;
}

/**
 * v5_adaptor_get_deviation - 获取偏离度
 */
float v5_adaptor_get_deviation(void)
{
    return g_adaptor.deviation;
}

/**
 * v5_adaptor_get_baseline - 获取本底值 (学习到的均值)
 */
float v5_adaptor_get_baseline(void)
{
    return g_adaptor.running_mean;
}

/**
 * v5_adaptor_get_stdev - 获取标准差
 */
float v5_adaptor_get_stdev(void)
{
    return g_adaptor.running_stdev;
}

/**
 * v5_adaptor_reset - 重置自适应模块
 */
void v5_adaptor_reset(void)
{
    memset(&g_adaptor, 0, sizeof(Lambda_Adaptor_t));
    g_adaptor.adaptive_delta = LAMBDA_THRESHOLD_DEFAULT;
    g_start_time = HAL_GetTick();
}

/* ============================================================================
 * 辅助函数
 * ============================================================================ */

/**
 * v5_adaptor_elapsed_ms - 获取已运行时间
 */
uint32_t v5_adaptor_elapsed_ms(void)
{
    return HAL_GetTick() - g_start_time;
}

/**
 * v5_adaptor_progress_percent - 获取学习进度
 */
uint8_t v5_adaptor_progress_percent(void)
{
    if (g_adaptor.samples >= ADAPTOR_LEARN_SAMPLES) {
        return 100;
    }
    return (uint8_t)((g_adaptor.samples * 100) / ADAPTOR_LEARN_SAMPLES);
}

/**
 * v5_adaptor_print_status - 打印状态
 */
void v5_adaptor_print_status(void)
{
    const char *phase_name[] = {
        "LEARNING", "LOCKED", "WARNING"
    };
    
    printf("\n[Lambda Adaptor Status]");
    printf("\n  Phase: %s", phase_name[g_adaptor.phase]);
    printf("\n  Samples: %lu / %d", g_adaptor.samples, ADAPTOR_LEARN_SAMPLES);
    printf("\n  Progress: %d%%", v5_adaptor_progress_percent());
    printf("\n  Baseline (μ): %.6f", g_adaptor.running_mean);
    printf("\n  Stdev (σ): %.6f", g_adaptor.running_stdev);
    printf("\n  Adaptive δ: %.6f", g_adaptor.adaptive_delta);
    printf("\n  Deviation: %.6f", g_adaptor.deviation);
    
    if (g_adaptor.phase == ADAPTOR_PHASE_LEARNING) {
        printf("\n  Status: Learning physical baseline...");
    } else {
        printf("\n  Status: Adaptive delta locked.");
    }
}

/**
 * v5_adaptor_get_stats - 获取统计
 */
void v5_adaptor_get_stats(Lambda_Adaptor_Stats_t *stats)
{
    stats->samples = g_adaptor.samples;
    stats->phase = g_adaptor.phase;
    stats->baseline = g_adaptor.running_mean;
    stats->stdev = g_adaptor.running_stdev;
    stats->adaptive_delta = g_adaptor.adaptive_delta;
    stats->deviation = g_adaptor.deviation;
    stats->progress = v5_adaptor_progress_percent();
}

/* ============================================================================
 * 物理意义解释
 * ============================================================================ */

/**
 * v5_adaptor_explain - 解释当前状态的物理意义
 */
void v5_adaptor_explain(void)
{
    float mu = g_adaptor.running_mean;
    float sigma = g_adaptor.running_stdev;
    float delta = g_adaptor.adaptive_delta;
    
    printf("\n" "="*60);
    printf("  Physical Interpretation");
    printf("="*60);
    
    printf("\n");
    printf("  μ (Baseline): %.4f\n", mu);
    if (mu < 0.01) {
        printf("    → Body is perfectly still.\n");
    } else if (mu < 0.05) {
        printf("    → Normal breathing/tremor.\n");
    } else {
        printf("    → Significant baseline noise.\n");
    }
    
    printf("  σ (Noise): %.4f\n", sigma);
    if (sigma < 0.01) {
        printf("    → Sensor or structure is stiff.\n");
    } else if (sigma < 0.03) {
        printf("    → Healthy biological noise level.\n");
    } else {
        printf("    → High mechanical play detected.\n");
    }
    
    printf("  δ (Tolerance): %.4f\n", delta);
    printf("    → 99.7%% of natural noise is tolerated.\n");
    printf("    → Only signals beyond this are 'errors'.\n");
    
    printf("\n" "="*60);
    printf("  Remember: λ fluctuation is not error.\n");
    printf("           λ fluctuation is BREATHING.\n");
    printf("="*60);
}

/* ============================================================================
 * 快速学习模式 (用于测试)
 * ============================================================================ */

#ifdef ADAPTOR_FAST_MODE

/**
 * v5_adaptor_fast_learn - 快速学习 (用于测试)
 *
 * @param samples: 模拟样本数
 * @param base_lambda: 基础λ值
 * @param noise: 噪声幅度
 */
void v5_adaptor_fast_learn(int samples, float base_lambda, float noise)
{
    v5_adaptor_reset();
    
    for (int i = 0; i < samples; i++) {
        float lambda = base_lambda + (noise * (rand() / (float)RAND_MAX - 0.5f));
        v5_adaptor_update(lambda);
    }
}

#endif

/* ============================================================================
 * 集成到主循环
 * ============================================================================ */

/*
 * 在 v6_p6_tick() 中集成:
 *
 * void v6_p6_tick(uint32_t now_ms)
 * {
 *     // Layer 1: 本能层
 *     v5_instinct_tick(now_ms);
 *
 *     // Layer 2: 共识层 (2ms周期)
 *     if (now_ms % 2 == 0) {
 *
 *         // 🆕 Lambda Adaptor (每个周期调用)
 *         float lambda = v5_ekf_get_innovation();
 *         float adaptive_delta = v5_adaptor_tick(lambda);
 *
 *         // 使用自适应δ
 *         if (v5_adaptor_is_locked()) {
 *             // 锁定后使用自适应δ
 *             g_current_delta = adaptive_delta;
 *         }
 *     }
 * }
 */

/*
 * 启动流程:
 *
 * 1. 上电后立即调用 v5_adaptor_init()
 * 2. 前4秒: Lambda Adaptor学习身体本底噪声
 * 3. 第4秒: 自动锁定自适应δ
 * 4. 第4秒后: 开始正式控制
 *
 * 这种"觉醒过程"非常优雅!
 */
