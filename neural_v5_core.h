/**
 * neural_v5_core.h - Neural-v5 L1推理层头文件 (P2.1更新)
 * 
 * 文件: neural_v5_core.h
 * 版本: v2.1 (P2.1 脑外科手术)
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * P2.1变更: 引用neural_v5_types.h
 * ============================================================================
 */

#ifndef NEURAL_V5_CORE_H
#define NEURAL_V5_CORE_H

#include <stdint.h>
#include <stdbool.h>
#include "neural_v5_types.h"  // P2.1: 使用统一类型

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * L1推理核心 (P2.1: 5维输入)
 * ============================================================================ */

/**
 * neural_v5_infer - L1推理: State → Control
 * 
 * P2.1更新: 5维输入
 * 
 * @param s: 输入状态 (5维特征)
 * @param a: 输出控制 (2维控制参数)
 */
void neural_v5_infer(const neural_state_t *s, neural_control_t *a);

/* ============================================================================
 * 权重管理 (P2.1: 5×2矩阵)
 * ============================================================================ */

/**
 * neural_v5_init_weights - 初始化本能权重
 * 
 * P2.1更新: 增加避障本能
 */
void neural_v5_init_weights(void);

/**
 * neural_v5_get_weights - 获取当前权重
 */
void neural_v5_get_weights(float w[NEURAL_INPUT_DIM][NEURAL_OUTPUT_DIM], 
                           float b[NEURAL_OUTPUT_DIM]);

/**
 * neural_v5_set_weights - 设置权重 (用于测试/加载)
 */
void neural_v5_set_weights(const float w[NEURAL_INPUT_DIM][NEURAL_OUTPUT_DIM],
                           const float b[NEURAL_OUTPUT_DIM]);

/**
 * neural_v5_print_weights - 打印权重 (调试用)
 */
void neural_v5_print_weights(void);

#ifdef __cplusplus
}
#endif

#endif // NEURAL_V5_CORE_H
