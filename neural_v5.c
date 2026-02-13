/**
 * neural_v5.c - Neural-v5 神经调节层核心实现
 * 
 * 文件: neural_v5.c
 * 版本: v0.1
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * Neural-v5完整架构:
 *  - B1: 特征提取 (neural_v5_feature.c)
 *  - B2: 推理层 (neural_v5_core.c)
 *  - B3: 进化器 (neural_v5_update.c)
 * 
 * 三层反射架构:
 *  L0: Reflex (本能层) - IK/PID/安全算子
 *  L1: Adapter (调节层) - 权重矩阵 W (8×4)
 *  L2: Critic (评价层) - 奖励函数 R
 * ============================================================================
 */

#include "neural_v5.h"
#include "neural_v5_feature.h"
#include "neural_v5_core.h"
#include "neural_v5_update.h"
#include <math.h>
#include <string.h>

/* ============================================================================
 * 全局变量
 * ============================================================================ */

// 权重矩阵 (128字节)
neural_weights_t g_neural_weights = {0};

// 当前状态和控制
neural_state_t g_neural_state = {0};
neural_control_t g_neural_control = {1.0f, 1.0f};  // 初始为中性

// 奖励状态
neural_reward_t g_neural_reward = {0};

// 配置
neural_config_t g_neural_config = {
    .learning_rate = NEURAL_LEARNING_RATE,
    .epsilon = NEURAL_EPSILON,
    .update_interval = NEURAL_UPDATE_INTERVAL,
    .enabled = false
};

// 内部状态
static uint32_t g_tick_count = 0;
static uint32_t g_last_update_tick = 0;

/* ============================================================================
 * 初始化
 * ============================================================================ */

void neural_v5_init(void)
{
    neural_v5_reset_weights();
    
    g_neural_state = (neural_state_t){0};
    g_neural_control = (neural_control_t){1.0f, 1.0f};
    g_neural_reward = (neural_reward_t){0};
    
    g_tick_count = 0;
    g_last_update_tick = 0;
    
    g_neural_config.enabled = true;
}

/**
 * 重置权重为初始值 (单位矩阵 + 小随机)
 */
void neural_v5_reset_weights(void)
{
    // 初始化为单位矩阵 (前2行为对角线)
    memset(&g_neural_weights, 0, sizeof(neural_weights_t));
    
    // 对角线权重为1.0
    g_neural_weights.w[0][0] = 1.0f;  // variance → lr
    g_neural_weights.w[1][1] = 1.0f;  // risk_trend → lr
    g_neural_weights.w[2][2] = 1.0f;  // consensus → entropy
    g_neural_weights.w[3][3] = 1.0f;  // margin → entropy
    
    // 添加小随机扰动 (-0.1~+0.1)
    for (int i = 0; i < NEURAL_W_ROWS; i++) {
        for (int j = 0; j < NEURAL_W_COLS; j++) {
            if (g_neural_weights.w[i][j] == 0.0f) {
                g_neural_weights.w[i][j] = ((float)rand() / RAND_MAX - 0.5f) * 0.1f;
            }
        }
    }
}

/* ============================================================================
 * 核心功能
 * ============================================================================ */

/**
 * 主循环调用
 * 1. 获取状态
 * 2. 前向传播
 * 3. 应用控制
 */
void neural_v5_tick(void)
{
    if (!g_neural_config.enabled) {
        return;
    }
    
    g_tick_count++;
    
    // Step 1: 获取状态 (从L0层提取特征)
    g_neural_state = neural_v5_get_state();
    
    // Step 2: 前向传播
    g_neural_control = neural_v5_forward(&g_neural_state);
    
    // Step 3: 应用控制 (修改L0层参数)
    neural_v5_apply_control(&g_neural_control);
    
    // Step 4: 计算奖励
    g_neural_reward.reward = neural_v5_compute_reward();
    
    // Step 5: 定期更新权重 (每N轮)
    if (g_tick_count - g_last_update_tick >= g_neural_config.update_interval) {
        neural_v5_update_weights();
        g_last_update_tick = g_tick_count;
    }
}

/**
 * 获取当前环境状态 (特征提取)
 * 
 * 从v5_posture_core提取4维核心特征:
 * - sensor_variance: 传感器方差 (环境动荡度)
 * - fall_risk_trend: 摔倒风险趋势 (危险度)
 * - consensus_offset: 共识偏移 (变异度)
 * - balance_margin: 平衡余量 (安全度)
 *
 * 注意: 此函数由neural_v5_feature.c实现
 */
// neural_v5_get_state() 在 neural_v5_feature.c 中实现

/**
 * 前向传播: State → Control
 * 
 * Control = tanh(W · State)
 * 
 * W: 8×4 权重矩阵
 * State: 4维输入
 * Control: 8维输出 (取前2维)
 */
neural_control_t neural_v5_forward(const neural_state_t *state)
{
    neural_control_t control = {1.0f, 1.0f};  // 默认中性
    
    if (!g_neural_config.enabled) {
        return control;
    }
    
    float s[NEURAL_W_COLS];
    s[0] = state->sensor_variance;
    s[1] = state->fall_risk_trend;
    s[2] = state->consensus_offset;
    s[3] = state->balance_margin;
    
    // 矩阵乘法: Hidden = W · State
    float h[NEURAL_W_ROWS] = {0};
    
    for (int i = 0; i < NEURAL_W_ROWS; i++) {
        h[i] = 0.0f;
        for (int j = 0; j < NEURAL_W_COLS; j++) {
            h[i] += g_neural_weights.w[i][j] * s[j];
        }
    }
    
    // tanh激活
    for (int i = 0; i < NEURAL_W_ROWS; i++) {
        h[i] = neural_tanh(h[i]);
    }
    
    // 提取控制输出 (前2维)
    // control[0]: 学习率乘数 (0.5~2.0)
    // control[1]: 熵增速度 (0.5~2.0)
    
    // 将tanh(-1~+1)映射到(0.5~2.0)
    control.lr_multiplier = neural_clamp(1.0f + h[0] * 0.5f, 0.5f, 2.0f);
    control.entropy_rate = neural_clamp(1.0f + h[2] * 0.5f, 0.5f, 2.0f);
    
    return control;
}

/**
 * 应用控制参数到L0层
 * 
 * 直接修改:
 * - v5_evo_config.base_lr (通过乘数)
 * - v5_bayes_config.entropy_speed (通过乘数)
 */
void neural_v5_apply_control(const neural_control_t *control)
{
    // TODO: 实际修改v5_evo_config和v5_bayes_config
    
    // 示例:
    // v5_evo_config.base_lr *= control->lr_multiplier;
    // v5_bayes_config.entropy_speed *= control->entropy_rate;
    
    // 当前仅记录
    (void)control;  // 避免警告
}

/**
 * 奖励计算 (L2层)
 * 
 * R = -(Fall_Risk) + (Consensus_Stability) + λ·(Stability_Term)
 * 
 * Fall_Risk: 0~1 (0=安全, 1=即将摔倒)
 * Consensus_Stability: 0~1 (0=分裂, 1=一致)
 * Stability_Term: 稳定性奖励 (避免频繁跳变)
 */
float neural_v5_compute_reward(void)
{
    // TODO: 从v5_posture_core和v5_evo_sync获取真实数据
    
    float fall_risk = g_neural_reward.fall_risk;
    float consensus_stab = g_neural_reward.consensus_stability;
    
    // 基础奖励
    float R = -fall_risk + consensus_stab;
    
    // 稳定性奖励 (简单版: 奖励接近1.0的值)
    // 避免lr_multiplier和entropy_rate频繁跳变
    float stability_bonus = 0.0f;
    if (g_neural_control.lr_multiplier > 0.8f && g_neural_control.lr_multiplier < 1.2f) {
        stability_bonus += 0.1f;
    }
    if (g_neural_control.entropy_rate > 0.8f && g_neural_control.entropy_rate < 1.2f) {
        stability_bonus += 0.1f;
    }
    
    R += stability_bonus * 0.1f;
    
    // 钳制到有效范围
    return neural_clamp(R, -1.0f, 2.0f);
}

/**
 * 权重更新 (Evolution Strategies)
 * 
 * W' = W + η · R · ε
 * 
 * η: 学习率 (0.01)
 * R: 奖励 (-1~+2)
 * ε: 随机扰动 (-0.1~+0.1)
 */
void neural_v5_update_weights(void)
{
    float R = g_neural_reward.reward;
    float eta = g_neural_config.learning_rate;
    float eps = g_neural_config.epsilon;
    
    // 对每个权重应用更新
    for (int i = 0; i < NEURAL_W_ROWS; i++) {
        for (int j = 0; j < NEURAL_W_COLS; j++) {
            // 生成随机扰动 ε ~ U(-0.1, +0.1)
            float epsilon = ((float)rand() / RAND_MAX - 0.5f) * 2.0f * eps;
            
            // W' = W + η · R · ε
            g_neural_weights.w[i][j] += eta * R * epsilon;
        }
    }
    
    g_neural_reward.update_count++;
}

/* ============================================================================
 * 辅助功能
 * ============================================================================ */

void neural_v5_get_weights(neural_weights_t *weights)
{
    memcpy(weights, &g_neural_weights, sizeof(neural_weights_t));
}

void neural_v5_set_weights(const neural_weights_t *weights)
{
    memcpy(&g_neural_weights, weights, sizeof(neural_weights_t));
}

void neural_v5_enable(bool enable)
{
    g_neural_config.enabled = enable;
}

void neural_v5_debug_print(void)
{
    // 打印状态
    printf("[Neural-v5] State: var=%.2f, risk=%.2f, cons=%.2f, margin=%.2f\n",
           g_neural_state.sensor_variance,
           g_neural_state.fall_risk_trend,
           g_neural_state.consensus_offset,
           g_neural_state.balance_margin);
    
    // 打印控制
    printf("[Neural-v5] Control: lr=%.2f, entropy=%.2f\n",
           g_neural_control.lr_multiplier,
           g_neural_control.entropy_rate);
    
    // 打印奖励
    printf("[Neural-v5] Reward: R=%.2f, updates=%u\n",
           g_neural_reward.reward,
           g_neural_reward.update_count);
    
    // 打印权重 (前4行)
    printf("[Neural-v5] Weights (top 4 rows):\n");
    for (int i = 0; i < 4; i++) {
        printf("  [%d] %.3f %.3f %.3f %.3f\n",
               i,
               g_neural_weights.w[i][0],
               g_neural_weights.w[i][1],
               g_neural_weights.w[i][2],
               g_neural_weights.w[i][3]);
    }
}
