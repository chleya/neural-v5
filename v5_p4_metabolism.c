/**
 * v5-Embodied P4: 本能与涌现 - 代谢引擎
 *
 * 文件: v5_p4_metabolism.c
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * P4核心功能:
 * 1. 痛觉涌现 (Pain Reflex)
 * 2. 疲劳进化 (Adaptive Fatigue)
 * 3. 好奇心权重 (Curiosity Bias)
 *
 * 核心理念: 代谢驱动学习
 */

#include "v5_p4_metabolism.h"
#include "neural_v5_fpu_optimized.h"
#include <string.h>

/* ============================================================================
 * 代谢状态机
 * ============================================================================ */

typedef enum {
    METABOLISM_RESTING = 0,    // 静息 (10Hz)
    METABOLISM_TRANSITION,     // 过渡
    METABOLISM_ACTIVE,         // 激活 (100Hz)
    METABOLISM_SURVIVAL        // 生存模式 (200Hz)
} metabolism_state_t;

/* ============================================================================
 * P4状态
 * ============================================================================ */

static p4_state_t g_p4_state;

/* ============================================================================
 * 配置
 * ============================================================================ */

#define PAIN_THRESHOLD           0.7f      // 痛觉阈值
#define FATIGUE_WINDOW_MS        10000     // 疲劳检测窗口 (10s)
#define CURIOSITY_THRESHOLD      0.02      // 好奇心触发阈值
#define CURIOSITY_UPDATE_RATE    0.01      // 好奇心权重更新率

/* ============================================================================
 * 内部函数
 * ============================================================================ */

/**
 * 更新疲劳度
 */
static void p4_update_fatigue(uint32_t dt_ms)
{
    // 累积活动量
    g_p4_state.activity_level += g_p4_state.metabolism_rate * dt_ms;
    
    // 衰减
    if (g_p4_state.activity_level > FATIGUE_WINDOW_MS) {
        g_p4_state.activity_level -= FATIGUE_WINDOW_MS;
    }
    
    // 计算疲劳度 (0 ~ 1)
    g_p4_state.fatigue = g_p4_state.activity_level / FATIGUE_WINDOW_MS;
    
    // 疲劳时增加刚度阈值
    g_p4_state.stiffness_threshold = 1.0f + g_p4_state.fatigue * 0.5f;
}

/**
 * 更新好奇心
 */
static void p4_update_curiosity(float sensor_variance)
{
    // 长期低方差触发好奇心
    if (sensor_variance < CURIOSITY_THRESHOLD) {
        g_p4_state.boredom_timer += 1;
    } else {
        g_p4_state.boredom_timer = 0;
    }
    
    // 触发好奇心探索
    if (g_p4_state.boredom_timer > 100) {  // 1秒低方差
        g_p4_state.curiosity_bias = CURIOSITY_UPDATE_RATE;
        g_p4_state.boredom_timer = 0;
    } else {
        g_p4_state.curiosity_bias *= 0.99;  // 衰减
    }
}

/**
 * 痛觉响应
 */
static void p4_pain_reflex(float fall_risk)
{
    if (fall_risk > PAIN_THRESHOLD) {
        // 痛觉触发: 代谢爆发 + 权重收缩
        g_p4_state.in_pain = 1;
        g_p4_state.metabolism_rate = 10.0f;  // 爆发
        
        // 临时增强避障权重
        g_p4_state.obstacle_multiplier = 2.0f;
    } else {
        g_p4_state.in_pain = 0;
        g_p4_state.obstacle_multiplier = 1.0f;
    }
}

/**
 * 代谢节律分频器
 */
static uint8_t p4_metabolism_tick(uint32_t dt_ms)
{
    static uint32_t tick_counter = 0;
    
    // 根据代谢率计算实际执行频率
    float effective_freq = 100.0f * g_p4_state.metabolism_rate;
    uint32_t tick_interval_ms = (uint32_t)(1000.0f / effective_freq);
    
    tick_counter += dt_ms;
    
    if (tick_counter >= tick_interval_ms) {
        tick_counter = 0;
        return 1;  // 需要执行
    }
    return 0;  // 跳过
}

/* ============================================================================
 * 外部函数实现
 * ============================================================================ */

void v5_p4_init(void)
{
    memset(&g_p4_state, 0, sizeof(g_p4_state));
    
    g_p4_state.metabolism_rate = 1.0f;  // 初始静息态
    g_p4_state.stiffness_threshold = 1.0f;
    g_p4_state.energy = 1.0f;
}

void v5_p4_update(uint32_t dt_ms, float fall_risk, float sensor_variance)
{
    // 1. 痛觉响应
    p4_pain_reflex(fall_risk);
    
    // 2. 疲劳更新
    p4_update_fatigue(dt_ms);
    
    // 3. 好奇心更新
    p4_update_curiosity(sensor_variance);
    
    // 4. 代谢节律分频
    if (p4_metabolism_tick(dt_ms)) {
        // 执行推理
        g_p4_state.inference_calls += 1;
    }
    
    // 5. 能量消耗
    float energy_cost = g_p4_state.metabolism_rate * 0.001f * dt_ms;
    g_p4_state.energy = max(0.0f, g_p4_state.energy - energy_cost);
    
    // 6. 更新时间
    g_p4_state.time_ms += dt_ms;
}

void v5_p4_get_state(p4_state_t *state)
{
    memcpy(state, &g_p4_state, sizeof(p4_state_t));
}

float v5_p4_get_stiffness_multiplier(void)
{
    // 刚度 = 基础阈值 × 痛觉增强 × 疲劳增强
    float multiplier = g_p4_state.stiffness_threshold;
    
    if (g_p4_state.in_pain) {
        multiplier *= 1.5f;  // 痛觉时更僵硬
    }
    
    return multiplier;
}

float v5_p4_get_obstacle_weight(void)
{
    // 障碍权重受好奇心和痛觉调节
    float base_weight = -0.5f;
    return base_weight * g_p4_state.obstacle_multiplier;
}

void v5_p4_print_status(void)
{
    printf("[P4] Metab=%.2fx | Fatigue=%.2f | Pain=%d | Curiosity=%.3f | Energy=%.2f\n",
           g_p4_state.metabolism_rate,
           g_p4_state.fatigue,
           g_p4_state.in_pain,
           g_p4_state.curiosity_bias,
           g_p4_state.energy);
}

/**
 * v5_metabolism_tick - 节律分频器 (用户要求的API)
 *
 * @param arousal: 觉醒度 (根据传感器计算)
 */
void v5_metabolism_tick(float arousal)
{
    if (arousal < LOW_THRESHOLD) {
        // 低代谢: 降频
        v5_set_system_clock(SLEEP_MODE);
    } else {
        // 激活: 提升频率
        v5_set_system_clock(BOOST_MODE);
    }
}

/**
 * v5_set_system_clock - 设置系统时钟模式
 */
void v5_set_system_clock(system_clock_mode_t mode)
{
    switch (mode) {
        case SLEEP_MODE:
            g_p4_state.metabolism_rate = 0.1f;  // 10Hz
            break;
            
        case NORMAL_MODE:
            g_p4_state.metabolism_rate = 1.0f;  // 100Hz
            break;
            
        case BOOST_MODE:
            g_p4_state.metabolism_rate = 10.0f;  // 1000Hz (FPU爆发)
            break;
    }
}
