/**
 * neural_v5_core.c - Neural-v5 L1推理层 (P2.1更新)
 * 
 * 文件: neural_v5_core.c
 * 版本: v2.1 (P2.1 脑外科手术)
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * P2.1变更: 神经网络扩容 (4维 → 5维)
 * 
 * 功能:
 *  1. neural_v5_infer: 矩阵乘法 + 激活映射 (5×2)
 *  2. 权重初始化: 本能权重 + 避障本能 (P2.1新增)
 * 
 * 核心算子:
 *  - State(5) × Weight(5×2) + Bias(2) → Control(2)
 *  - 激活: sum → [0.5, 2.0] 映射
 * ============================================================================
 */

#include "neural_v5_core.h"
#include "neural_v5_types.h"  // P2.1: 使用统一类型
#include <string.h>

/* ============================================================================
 * 全局权重 (P2.1: 5×2 = 10个权重)
 * ============================================================================ */

// 权重矩阵: W[5][2] (5个输入 × 2个输出)
// P2.1新增: 最后一行处理 obstacle_proximity
float g_neural_w[NEURAL_INPUT_DIM][NEURAL_OUTPUT_DIM] = {
    // 输入 → lr_multiplier | entropy_rate
    {0.0f, 0.0f},    // [0] sensor_variance
    {0.5f, 0.3f},    // [1] fall_risk_trend
    {0.0f, 0.8f},    // [2] consensus_offset
    {0.0f, 0.0f},    // [3] balance_margin
    // P2.1新增: 避障本能
    {-0.5f, 0.8f}    // [4] obstacle_proximity → lr/entropy
};

// 偏置向量: Bias[2]
float g_neural_b[NEURAL_OUTPUT_DIM] = {
    0.0f,    // lr_multiplier偏置
    0.0f     // entropy_rate偏置
};

/* ============================================================================
 * L1推理核心 (P2.1更新)
 * ============================================================================ */

/**
 * neural_v5_infer - L1推理: State → Control
 * 
 * P2.1更新: 5维输入
 * 
 * 计算: Control = f(W^T × State + Bias)
 * 
 * @param s: 输入状态 (5维特征)
 * @param a: 输出控制 (2维控制参数)
 */
void neural_v5_infer(const neural_state_t *s, neural_control_t *a)
{
    // P2.1: 状态向量 (5维)
    float state[NEURAL_INPUT_DIM] = {
        s->sensor_variance,      // [0]
        s->fall_risk_trend,      // [1]
        s->consensus_offset,      // [2]
        s->balance_margin,        // [3]
        s->obstacle_proximity     // [4] P2.1新增
    };
    
    // 矩阵乘法: Hidden = W^T × State
    // W是[5×2], State是[5], Hidden是[2]
    float hidden[NEURAL_OUTPUT_DIM] = {0.0f, 0.0f};
    
    for (int out_idx = 0; out_idx < NEURAL_OUTPUT_DIM; out_idx++) {
        float sum = g_neural_b[out_idx];  // 偏置
        
        // P2.1: 循环从4扩展到5
        for (int in_idx = 0; in_idx < NEURAL_INPUT_DIM; in_idx++) {
            sum += g_neural_w[in_idx][out_idx] * state[in_idx];
        }
        
        hidden[out_idx] = sum;
    }
    
    // 激活映射: 1.0 + sum → [0.5, 2.0]
    a->lr_multiplier = neural_clampf(1.0f + hidden[0], 0.5f, 2.0f);
    a->entropy_rate = neural_clampf(1.0f + hidden[1], 0.5f, 2.0f);
}

/* ============================================================================
 * 权重管理 (P2.1更新)
 * ============================================================================ */

/**
 * neural_v5_init_weights - 初始化本能权重 (P2.1更新)
 * 
 * P2.1变更: 增加避障本能初始化
 * 
 * "出厂设置": 让Neural-v5在启动时表现得与v1.0一致
 * 同时赋予避障本能:
 *  - W[4][0] (Obstacle→LR) = -0.5: 离得越近，步子越小
 *  - W[4][1] (Obstacle→Entropy) = 0.8: 离得越近，阻尼越大
 */
void neural_v5_init_weights(void)
{
    // ========== P2.1: 前8个权重保持原有本能 ==========
    g_neural_w[0][0] = 0.0f;   // sensor_variance → lr
    g_neural_w[0][1] = 0.0f;   // sensor_variance → entropy
    
    g_neural_w[1][0] = 0.5f;   // fall_risk_trend → lr
    g_neural_w[1][1] = 0.3f;   // fall_risk_trend → entropy
    
    g_neural_w[2][0] = 0.0f;   // consensus_offset → lr
    g_neural_w[2][1] = 0.8f;   // consensus_offset → entropy
    
    g_neural_w[3][0] = 0.0f;   // balance_margin → lr
    g_neural_w[3][1] = 0.0f;   // balance_margin → entropy
    
    // ========== P2.1: 避障本能 ==========
    // W[4][0] (Obstacle→LR): 设为负值 (-0.5)
    // 含义: 离障碍物越近，学习率越低 (谨慎)
    g_neural_w[4][0] = -0.5f;
    
    // W[4][1] (Obstacle→Entropy): 设为正值 (+0.8)
    // 含义: 离障碍物越近，阻尼越大 (稳重)
    g_neural_w[4][1] = 0.8f;
    
    // 偏置初始化
    g_neural_b[0] = 0.0f;
    g_neural_b[1] = 0.0f;
}

/**
 * neural_v5_get_weights - 获取当前权重
 */
void neural_v5_get_weights(float w[NEURAL_INPUT_DIM][NEURAL_OUTPUT_DIM], float b[NEURAL_OUTPUT_DIM])
{
    memcpy(w, g_neural_w, sizeof(g_neural_w));
    memcpy(b, g_neural_b, sizeof(g_neural_b));
}

/**
 * neural_v5_set_weights - 设置权重 (用于加载预训练模型)
 */
void neural_v5_set_weights(const float w[NEURAL_INPUT_DIM][NEURAL_OUTPUT_DIM], const float b[NEURAL_OUTPUT_DIM])
{
    memcpy(g_neural_w, w, sizeof(g_neural_w));
    memcpy(g_neural_b, b, sizeof(g_neural_b));
}

/**
 * neural_v5_print_weights - 打印权重矩阵
 */
void neural_v5_print_weights(void)
{
    printf("\n[Neural-v5 Weights (P2.1)]\n");
    printf("  Input                LR      ENT\n");
    printf("  ──────────────────────────────────\n");
    printf("  sensor_variance    %6.3f  %6.3f\n", g_neural_w[0][0], g_neural_w[0][1]);
    printf("  fall_risk_trend   %6.3f  %6.3f\n", g_neural_w[1][0], g_neural_w[1][1]);
    printf("  consensus_offset   %6.3f  %6.3f\n", g_neural_w[2][0], g_neural_w[2][1]);
    printf("  balance_margin     %6.3f  %6.3f\n", g_neural_w[3][0], g_neural_w[3][1]);
    printf("  obstacle_proximit  %6.3f  %6.3f  ← P2.1 避障本能\n", g_neural_w[4][0], g_neural_w[4][1]);
    printf("  ──────────────────────────────────\n");
    printf("  Bias               %6.3f  %6.3f\n", g_neural_b[0], g_neural_b[1]);
}
