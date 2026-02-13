/**
 * neural_v5.h - Neural-v5 神经调节层主头文件 (P2更新)
 * 
 * 文件: neural_v5.h
 * 版本: v2.0 (P2 语义扩展)
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * P2变更:
 *  - 使用 neural_v5_types.h
 *  - 状态维度: 4维 → 5维
 * ============================================================================
 * Neural-v5: 15KB培养皿中的适应性智能
 * 
 * 分层架构:
 * - L0: Reflex (本能层) - 现有v1.0代码
 * - L1: Adapter (调节层) - 权重矩阵 W (5×2)
 * - L2: Critic (评价层) - 奖励函数 R (含障碍物惩罚)
 * 
 * 核心约束:
 * - RAM增量: < 1KB
 * - 权重矩阵: 128字节
 * - 运行时: < 0.1ms/周期
 * ============================================================================
 */

#ifndef NEURAL_V5_H
#define NEURAL_V5_H

#include <stdint.h>
#include <stdbool.h>
#include "neural_v5_types.h"  // P2更新: 使用统一类型定义

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 宏定义 (向后兼容)
 * ============================================================================ */

// P2: 状态维度从4维扩展到5维
#define NEURAL_STATE_DIM    NEURAL_STATE_DIM       // 5 (from types.h)
#define NEURAL_CONTROL_DIM  NEURAL_CONTROL_DIM     // 2 (from types.h)
#define NEURAL_UPDATE_INTERVAL  5   // 每5轮更新一次

/* ============================================================================
 * 数据结构定义
 * ============================================================================ */

// 神经状态 (输入特征)
typedef struct {
    float sensor_variance;     // 传感器方差 (0~1)
    float fall_risk_trend;     // 摔倒风险趋势 (-1~+1)
    float consensus_offset;    // 共识偏移 (0~1)
    float balance_margin;      // 平衡余量 (0~1)
} neural_state_t;

// 神经控制 (输出控制)
typedef struct {
    float lr_multiplier;       // 学习率乘数 (0.5~2.0)
    float entropy_rate;        // 熵增速度 (0.5~2.0)
} neural_control_t;

// 权重矩阵
typedef struct {
    float w[NEURAL_W_ROWS][NEURAL_W_COLS];  // 8×4 权重矩阵
} neural_weights_t;

// 奖励状态
typedef struct {
    float fall_risk;           // 摔倒风险 (0~1)
    float consensus_stability; // 共识稳定性 (0~1)
    float reward;              // 综合奖励 (-1~+2)
    uint32_t update_count;     // 更新次数
} neural_reward_t;

// 配置
typedef struct {
    float learning_rate;
    float epsilon;
    uint8_t update_interval;
    bool enabled;
} neural_config_t;

/* ============================================================================
 * 全局变量 (在neural_v5.c中定义)
 * ============================================================================ */

// 权重矩阵 (128字节)
extern neural_weights_t g_neural_weights;

// 当前状态和控制
extern neural_state_t g_neural_state;
extern neural_control_t g_neural_control;

// 奖励状态
extern neural_reward_t g_neural_reward;

// 配置
extern neural_config_t g_neural_config;

/* ============================================================================
 * 核心API
 * ============================================================================ */

/**
 * 初始化Neural-v5
 */
void neural_v5_init(void);

/**
 * 主循环调用 (每周期)
 * 1. 获取状态 (从neural_v5_feature.c)
 * 2. 前向传播
 * 3. 应用控制
 */
void neural_v5_tick(void);

/**
 * 获取当前环境状态 (特征提取)
 * 由neural_v5_feature.c实现
 */
void neural_v5_get_state(neural_state_t *state);

/**
 * 前向传播: State → Control
 * Control = tanh(W · State)
 */
neural_control_t neural_v5_forward(const neural_state_t *state);

/**
 * 应用控制参数到L0层
 * 直接修改v5_evo_config和v5_bayes_config
 */
void neural_v5_apply_control(const neural_control_t *control);

/**
 * 奖励计算 (L2层)
 * R = -(Fall_Risk) + (Consensus_Stability)
 */
float neural_v5_compute_reward(void);

/**
 * 权重更新 (Evolution Strategies)
 * W' = W + η · R · ε
 */
void neural_v5_update_weights(void);

/**
 * 获取权重快照 (用于调试)
 */
void neural_v5_get_weights(neural_weights_t *weights);

/**
 * 设置权重 (用于测试)
 */
void neural_v5_set_weights(const neural_weights_t *weights);

/**
 * 重置权重为初始值
 */
void neural_v5_reset_weights(void);

/**
 * 启用/禁用Neural-v5
 */
void neural_v5_enable(bool enable);

/**
 * 获取调试信息
 */
void neural_v5_debug_print(void);

/* ============================================================================
 * 数学工具
 * ============================================================================ */

// tanh激活函数 (内联)
static inline float neural_tanh(float x) {
    return (float)tanh(x);
}

// 钳制函数 (内联)
static inline float neural_clamp(float x, float min_val, float max_val) {
    if (x < min_val) return min_val;
    if (x > max_val) return max_val;
    return x;
}

#ifdef __cplusplus
}
#endif

#endif // NEURAL_V5_H
