/**
 * neural_v5_feature.h - Neural-v5 特征提取器头文件 (P2阶段)
 * 
 * 文件: neural_v5_feature.h
 * 版本: v2.0 (P2 语义扩展)
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * P2变更:
 *  - neural_v5_get_state: 4维 → 5维
 *  - 新增 obstacle_proximity
 * ============================================================================
 */

#ifndef NEURAL_V5_FEATURE_H
#define NEURAL_V5_FEATURE_H

#include <stdint.h>
#include <stdbool.h>
#include "neural_v5_types.h"  // P2更新: 使用neural_v5_types.h

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量定义
 * ============================================================================ */

// 特征历史窗口大小
#define FEATURE_HISTORY_SIZE    10

// 低通滤波Alpha值 (0.0~1.0)
#define FEATURE_SMOOTH_ALPHA    0.8f

/* ============================================================================
 * 函数声明 (P2更新)
 * ============================================================================ */

/**
 * neural_v5_get_state - 获取5维神经特征 (P2更新)
 * 
 * 从L0本能层提取5维核心特征:
 * - sensor_variance: 地形粗糙度 (归一化到0~1)
 * - fall_risk_trend: 稳定性变化 (-1~+1)
 * - consensus_offset: 传感器信任冲突 (0~1)
 * - balance_margin: 重心安全距离 (0~1)
 * - obstacle_proximity: 障碍物逼近度 (0~1) (P2新增)
 * 
 * @param state: 输出特征结构体 (由调用者分配)
 */
void neural_v5_get_state(neural_state_t *state);

/**
 * neural_v5_feature_debug_print - 打印特征调试信息 (4维)
 */
void neural_v5_feature_debug_print(void);

/**
 * neural_v5_feature_print_debug_extended - 打印调试信息 (P2扩展, 5维)
 * 
 * P2新增函数
 */
void neural_v5_feature_print_debug_extended(void);

/**
 * neural_v5_feature_reset - 重置特征状态
 */
void neural_v5_feature_reset(void);

#ifdef __cplusplus
}
#endif

#endif // NEURAL_V5_FEATURE_H
