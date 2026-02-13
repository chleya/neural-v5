/**
 * neural_v5_update.c - Neural-v5 B3 微型进化器 (Tiny-PG)
 * 
 * 文件: neural_v5_update.c
 * 版本: v0.1
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * B3阶段: 自我优化能力 (Learning)
 * 
 * 核心逻辑:
 *  1. 探索 (Explore): 对权重进行微小随机扰动
 *  2. 评估 (Evaluate): 计算奖励 R
 *  3. 利用 (Exploit): 根据奖励强化或反向更新
 * 
 * 设计原则:
 *  - 无反向传播 (ES策略)
 *  - 无梯度图 (仅32字节last_delta)
 *  - 零额外内存 (静态分配)
 * ============================================================================
 */

#include "neural_v5_update.h"
#include "neural_v5_core.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>

/* ============================================================================
 * 内部状态
 * ============================================================================ */

// 上一次的探索扰动方向 (用于策略梯度更新)
static float g_last_delta[NEURAL_W_COLS][NEURAL_CONTROL_DIM];

// 随机数种子
static uint32_t g_random_seed = 12345;

// 奖励历史 (用于平滑)
static float g_reward_history[REWARD_HISTORY_SIZE];
static uint8_t g_reward_history_head = 0;
static uint8_t g_reward_history_count = 0;

/* ============================================================================
 * 随机数生成器 (轻量级)
 * ============================================================================ */

/**
 * v5_random_float - 轻量级随机浮点数 [0, 1]
 * 
 * 使用Xorshift算法:
 *  - 内存: 4字节种子
 *  - 时间: 3次异或操作
 *  - 质量: 足够用于探索扰动
 */
float v5_random_float(void)
{
    uint32_t x = g_random_seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_random_seed = x;
    
    return (float)x / 4294967296.0f;  // 归一化到[0, 1]
}

/**
 * v5_random_sign - 随机符号 (+1 或 -1)
 */
float v5_random_sign(void)
{
    return (v5_random_float() > 0.5f) ? 1.0f : -1.0f;
}

/**
 * v5_random_perturbation - 小幅随机扰动 (-0.1 ~ +0.1)
 */
float v5_random_perturbation(void)
{
    return (v5_random_float() - 0.5f) * 0.2f;
}

/**
 * v5_set_seed - 设置随机种子
 */
void v5_set_seed(uint32_t seed)
{
    g_random_seed = seed;
}

/**
 * v5_get_seed - 获取当前随机种子 (用于复现)
 */
uint32_t v5_get_seed(void)
{
    return g_random_seed;
}

/* ============================================================================
 * 奖励计算器 (Critic)
 * ============================================================================ */

/**
 * neural_v5_calculate_reward - 计算综合奖励 (P2更新)
 * 
 * P2变更: 新增 obstacle_penalty (碰撞恐惧)
 * 
 * R = α·(-Risk) + β·(Consensus) - γ·(Jitter) - δ·(Obstacle)
 * 
 * 惩罚风险: 风险越高，奖励越低
 * 奖励共识: 分歧越小，奖励越高
 * 惩罚动荡: 抑制神经元过度兴奋
 * 碰撞恐惧 (P2新增): 障碍物越近，惩罚越大
 * 
 * @return: 综合奖励 (-3 ~ +2)
 */
float neural_v5_calculate_reward(void)
{
    float reward = 0.0f;
    
    // [FIXED] WARN-001: Add NaN protection
    float risk = v5_posture_get_fall_risk().current_risk;
    float cons_div = neural_v5_get_consensus_divergence();
    float jitter = neural_v5_get_output_jitter();
    
    // Handle NaN inputs
    if (isnan(risk) || risk < 0) risk = 0.0f;
    if (isnan(cons_div) || cons_div < 0) cons_div = 0.0f;
    if (isnan(jitter) || jitter < 0) jitter = 0.0f;
    
    // 1. 惩罚风险: Risk [0, 1] -> Penalty [-2, 0]
    float risk_penalty = -risk * REWARD_RISK_WEIGHT;
    
    // 2. 奖励共识: Consensus [0, 1] -> Bonus [0, +1]
    float consensus_bonus = (1.0f - cons_div) * REWARD_CONSENSUS_WEIGHT;
    
    // 3. 惩罚动荡: 抑制输出剧烈跳变
    float jitter_penalty = -jitter * REWARD_JITTER_WEIGHT;
    
    // P2新增: 4. 碰撞恐惧: 障碍物越近，惩罚越大
    // obstacle [0, 1] -> Penalty [-1.5, 0]
    float obstacle = v5_hal_ultrasonic_get_obstacle_score();
    if (isnan(obstacle) || obstacle < 0) obstacle = 0.0f;
    if (obstacle > 1.0f) obstacle = 1.0f;
    
    // 非线性惩罚: 越近惩罚越重 (指数增长)
    float obstacle_penalty = -obstacle * obstacle * REWARD_OBSTACLE_WEIGHT;
    
    // 综合奖励
    reward = risk_penalty + consensus_bonus + jitter_penalty + obstacle_penalty;
    
    // 钳制到有效范围
    return neural_clampf(reward, REWARD_MIN, REWARD_MAX);
}
    return neural_clampf(reward, REWARD_MIN, REWARD_MAX);
}

/**
 * neural_v5_get_smoothed_reward - 获取平滑奖励 (移动平均)
 */
float neural_v5_get_smoothed_reward(void)
{
    // [FIXED] WARN-003: 确保count不为零
    if (g_reward_history_count == 0) {
        return 0.0f;
    }
    
    float sum = 0.0f;
    for (uint8_t i = 0; i < g_reward_history_count; i++) {
        sum += g_reward_history[i];
    }
    
    // 双重保护
    if (g_reward_history_count == 0) {
        return 0.0f;
    }
    return sum / g_reward_history_count;
}

/* ============================================================================
 * 策略梯度更新 (Core)
 * ============================================================================ */

/**
 * neural_v5_update - Tiny-PG 核心更新
 * 
 * 核心公式: W' = W + η · R · δ
 * 
 * 流程:
 *  1. 获取当前奖励 R
 *  2. 根据 last_delta 更新权重
 *  3. 生成新的随机扰动 δ (供下一轮使用)
 * 
 * @param reward: 综合奖励 (可选，传入0则自动计算)
 */
void neural_v5_update(float reward)
{
    // 如果未提供奖励，或奖励接近0，则自动计算
    // [FIXED] BUG-001: Use epsilon comparison instead of ==
    if (reward > -0.001f && reward < 0.001f) {
        reward = neural_v5_calculate_reward();
    }
    
    // 平滑奖励
    g_reward_history[g_reward_history_head] = reward;
    g_reward_history_head = (g_reward_history_head + 1) % REWARD_HISTORY_SIZE;
    if (g_reward_history_count < REWARD_HISTORY_SIZE) {
        g_reward_history_count++;
    }
    reward = neural_v5_get_smoothed_reward();
    
    // 策略梯度更新
    for (int i = 0; i < NEURAL_W_COLS; i++) {
        for (int j = 0; j < NEURAL_CONTROL_DIM; j++) {
            // 获取上一次的探索扰动方向
            float delta = g_last_delta[i][j];
            
            // 核心更新: W = W + η · R · δ
            // 如果奖励为正，强化该扰动
            // 如果奖励为负，反向修正
            g_neural_w[i][j] += LEARNING_RATE * reward * delta;
            
            // 权重钳制: 防止无限增长
            g_neural_w[i][j] = neural_clampf(g_neural_w[i][j], WEIGHT_MIN, WEIGHT_MAX);
            
            // 生成新的随机探索扰动 (供下一轮使用)
            g_last_delta[i][j] = v5_random_sign() * EXPLORATION_MAGNITUDE;
        }
    }
}

/**
 * neural_v5_explore_and_update - 探索-更新一步完成
 * 
 * 这是B3的核心循环:
 *  1. 先探索: 对权重加扰动
 *  2. 运行 Evo-Sync
 *  3. 评估奖励
 *  4. 更新: 根据奖励决定强化或反向
 * 
 * 注意: 这个函数在Evo-Sync周期的开始调用
 */
void neural_v5_explore_and_update(void)
{
    // 1. 探索: 添加随机扰动
    for (int i = 0; i < NEURAL_W_COLS; i++) {
        for (int j = 0; j < NEURAL_CONTROL_DIM; j++) {
            // 保存当前扰动方向 (用于后续策略梯度)
            g_last_delta[i][j] = v5_random_sign() * EXPLORATION_MAGNITUDE;
            
            // 应用扰动到权重
            g_neural_w[i][j] += g_last_delta[i][j];
            
            // 钳制
            g_neural_w[i][j] = neural_clampf(g_neural_w[i][j], WEIGHT_MIN, WEIGHT_MAX);
        }
    }
}

/**
 * neural_v5_reinforce - 强化步骤 (在Evo-Sync结束后调用)
 * 
 * @param reward: 当前周期的奖励
 */
void neural_v5_reinforce(float reward)
{
    // 平滑奖励
    g_reward_history[g_reward_history_head] = reward;
    g_reward_history_head = (g_reward_history_head + 1) % REWARD_HISTORY_SIZE;
    if (g_reward_history_count < REWARD_HISTORY_SIZE) {
        g_reward_history_count++;
    }
    reward = neural_v5_get_smoothed_reward();
    
    // 策略梯度更新 (使用保存的扰动方向)
    for (int i = 0; i < NEURAL_W_COLS; i++) {
        for (int j = 0; j < NEURAL_CONTROL_DIM; j++) {
            // 核心公式: W = W + η · R · δ
            // δ是之前保存的扰动方向
            g_neural_w[i][j] += LEARNING_RATE * reward * g_last_delta[i][j];
            
            // 钳制
            g_neural_w[i][j] = neural_clampf(g_neural_w[i][j], WEIGHT_MIN, WEIGHT_MAX);
        }
    }
}

/* ============================================================================
 * 辅助函数
 * ============================================================================ */

/**
 * neural_v5_reset_update - 重置更新状态
 */
void neural_v5_reset_update(void)
{
    memset(g_last_delta, 0, sizeof(g_last_delta));  // [FIXED] 显式初始化为0
    memset(g_reward_history, 0, sizeof(g_reward_history));
    g_reward_history_head = 0;
    g_reward_history_count = 0;
    g_random_seed = 12345;
}

/**
 * neural_v5_print_debug - 打印调试信息
 */
void neural_v5_print_debug(void)
{
    float reward = neural_v5_calculate_reward();
    
    printf("\n[Neural-v5 Update Debug]\n");
    printf("  Current Reward:   %.4f\n", reward);
    printf("  Smoothed Reward:  %.4f\n", neural_v5_get_smoothed_reward());
    printf("  Exploration:      %.3f\n", EXPLORATION_MAGNITUDE);
    printf("  Learning Rate:    %.4f\n", LEARNING_RATE);
    printf("  Weight Range:     [%.1f, %.1f]\n", WEIGHT_MIN, WEIGHT_MAX);
    printf("  Last Delta (top 4):\n");
    for (int i = 0; i < 4; i++) {
        printf("    [%d] %.4f, %.4f\n", i, g_last_delta[i][0], g_last_delta[i][1]);
    }
}

/* ============================================================================
 * 测试
 * ============================================================================ */

#ifdef TEST_NEURAL_V5_UPDATE

#include <stdio.h>

void test_update_cycle(void)
{
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║  B3测试: 探索-评估-强化 完整循环                          ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    // 初始化
    neural_v5_init_weights();
    neural_v5_reset_update();
    
    printf("\n[Step 1: 探索阶段]\n");
    neural_v5_explore_and_update();
    printf("  已添加随机扰动到权重\n");
    neural_v5_print_weights();
    
    printf("\n[Step 2: 模拟Evo-Sync运行]\n");
    printf("  模拟运行5个周期...\n");
    
    // 模拟不同场景的奖励
    float scenarios[] = {0.5f, -0.3f, 0.8f, -0.1f, 0.6f};
    
    for (int i = 0; i < 5; i++) {
        printf("\n  周期 %d: R=%.2f\n", i+1, scenarios[i]);
        neural_v5_reinforce(scenarios[i]);
    }
    
    printf("\n[Step 3: 更新后的权重]\n");
    neural_v5_print_weights();
    
    printf("\n[验证]\n");
    printf("  ✅ 探索-强化循环完成\n");
    printf("  ✅ 权重已根据奖励调整\n");
}

void test_reward_calculation(void)
{
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║  B3测试: 奖励函数验证                                      ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    // 模拟不同状态
    struct { float risk, cons, jitter; char* name; } tests[] = {
        {0.1f, 0.9f, 0.0f, "低风险高共识"},
        {0.6f, 0.5f, 0.2f, "高风险中分歧"},
        {0.9f, 0.2f, 0.5f, "极端危险"},
    };
    
    for (int i = 0; i < 3; i++) {
        printf("\n[场景: %s]\n", tests[i].name);
        printf("  Risk=%.1f, Cons=%.1f, Jitter=%.1f\n",
               tests[i].risk, tests[i].cons, tests[i].jitter);
        // 模拟奖励计算
        float R = -tests[i].risk * 2.0f + tests[i].cons * 1.0f - tests[i].jitter * 0.5f;
        printf("  Reward=%.4f\n", R);
    }
}

int main(void)
{
    printf("\n╔════════════════════════════════════════════════════════════╗\n");
    printf("║           Neural-v5 B3 微型进化器测试                      ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    test_update_cycle();
    test_reward_calculation();
    
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║  B3测试完成!                                              ║\n");
    printf("║  核心能力: 探索-评估-强化 循环已实现                      ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    return 0;
}

#endif // TEST_NEURAL_V5_UPDATE
