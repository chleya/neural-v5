/**
 * neural_v5_update.h - Neural-v5 B3 微型进化器头文件 (Tiny-PG)
 * 
 * 文件: neural_v5_update.h
 * 版本: v0.1
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * B3阶段: 自我优化能力 (Learning)
 * 
 * 核心逻辑:
 *  - 探索: 对权重进行微小随机扰动
 *  - 评估: 计算奖励 R
 *  - 强化: 根据奖励更新权重
 * ============================================================================
 */

#ifndef NEURAL_V5_UPDATE_H
#define NEURAL_V5_UPDATE_H

#include <stdint.h>
#include <stdbool.h>
#include "neural_v5.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 奖励配置
 * ============================================================================ */

#define REWARD_RISK_WEIGHT      2.0f      // 风险惩罚权重
#define REWARD_CONSENSUS_WEIGHT 1.0f      // 共识奖励权重
#define REWARD_JITTER_WEIGHT    0.5f      // 动荡惩罚权重
#define REWARD_MIN             -2.0f      // 最小奖励
#define REWARD_MAX             +2.0f      // 最大奖励
#define REWARD_HISTORY_SIZE     5         // 奖励平滑窗口

/* ============================================================================
 * 学习配置
 * ============================================================================ */

#define LEARNING_RATE          0.01f      // 学习率
#define EXPLORATION_MAGNITUDE  0.1f       // 探索扰动幅度
#define WEIGHT_MIN            -2.0f       // 权重下限
#define WEIGHT_MAX            +2.0f       // 权重上限

/* ============================================================================
 * 随机数生成器
 * ============================================================================ */

/**
 * v5_random_float - 生成[0, 1]随机浮点数
 */
float v5_random_float(void);

/**
 * v5_random_sign - 生成随机符号 (+1 或 -1)
 */
float v5_random_sign(void);

/**
 * v5_random_perturbation - 生成小幅随机扰动 (-0.1 ~ +0.1)
 */
float v5_random_perturbation(void);

/**
 * v5_set_seed - 设置随机种子
 */
void v5_set_seed(uint32_t seed);

/**
 * v5_get_seed - 获取当前随机种子
 */
uint32_t v5_get_seed(void);

/* ============================================================================
 * 奖励计算器 (Critic)
 * ============================================================================ */

/**
 * neural_v5_calculate_reward - 计算综合奖励
 * 
 * R = α·(-Risk) + β·(Consensus) - γ·(Jitter)
 * 
 * @return: 综合奖励 (-2 ~ +2)
 */
float neural_v5_calculate_reward(void);

/**
 * neural_v5_get_smoothed_reward - 获取平滑奖励 (移动平均)
 */
float neural_v5_get_smoothed_reward(void);

/**
 * neural_v5_get_consensus_divergence - 获取共识分歧度 (外部依赖)
 * 
 * 由neural_v5_feature.c实现
 */
float neural_v5_get_consensus_divergence(void);

/**
 * neural_v5_get_output_jitter - 获取输出跳变度 (外部依赖)
 * 
 * 由neural_v5_core.c实现
 */
float neural_v5_get_output_jitter(void);

/* ============================================================================
 * 策略梯度更新 (Core)
 * ============================================================================ */

/**
 * neural_v5_update - Tiny-PG 核心更新
 * 
 * 核心公式: W' = W + η · R · δ
 * 
 * @param reward: 综合奖励 (传入0则自动计算)
 */
void neural_v5_update(float reward);

/**
 * neural_v5_explore_and_update - 探索-更新一步完成
 * 
 * 在Evo-Sync周期开始时调用:
 *  1. 添加随机扰动到权重
 *  2. 保存扰动方向供后续强化使用
 */
void neural_v5_explore_and_update(void);

/**
 * neural_v5_reinforce - 强化步骤
 * 
 * 在Evo-Sync周期结束后调用:
 *  根据奖励更新权重
 * 
 * @param reward: 当前周期的奖励
 */
void neural_v5_reinforce(float reward);

/* ============================================================================
 * 状态管理
 * ============================================================================ */

/**
 * neural_v5_reset_update - 重置更新状态
 */
void neural_v5_reset_update(void);

/**
 * neural_v5_print_debug - 打印调试信息
 */
void neural_v5_print_debug(void);

#ifdef __cplusplus
}
#endif

#endif // NEURAL_V5_UPDATE_H
