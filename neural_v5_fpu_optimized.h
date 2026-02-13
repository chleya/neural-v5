/**
 * neural_v5_fpu_optimized.h - Neural-v5 FPU 硬件加速头文件
 *
 * 文件: neural_v5/neural_v5_fpu_optimized.h
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * ============================================================================
 * 优化目标:
 * - 矩阵乘法: 利用 FPU 硬件加速
 * - 除法优化: 使用 FPU 倒数近似
 * - 推理耗时: < 0.1ms (目标: < 50us)
 *
 * 硬件配置:
 * - MCU: STM32F407VE (Cortex-M4 with FPU)
 * - FPU: 单精度浮点硬件加速
 * ============================================================================
 */

#ifndef NEURAL_V5_FPU_OPTIMIZED_H
#define NEURAL_V5_FPU_OPTIMIZED_H

#include <stdint.h>
#include <stdbool.h>
#include "neural_v5_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 宏定义
 * ============================================================================ */

// FPU 优化开关
#define NEURAL_FPU_ENABLED 1
#define USE_CMSIS_DSP 1

/* ============================================================================
 * 外部函数声明
 * ============================================================================ */

/**
 * neural_v5_fpu_infer_cmsis - CMSIS-DSP 加速推理
 *
 * @param state: 输入状态 (5维)
 * @param control: 输出控制 (2维)
 *
 * @note: 需要包含 arm_math.h
 */
void neural_v5_fpu_infer_cmsis(const neural_state_t *state, neural_control_t *control);

/**
 * neural_v5_fpu_infer - 纯 FPU 推理 (无 CMSIS)
 */
void neural_v5_fpu_infer(const neural_state_t *state, neural_control_t *control);

/**
 * neural_fpu_inv - FPU 优化除法
 *
 * @param x: 输入 (>0)
 * @return: 1/x
 *
 * @note: 比标准除法快 2~3 倍
 */
float neural_fpu_inv(float x);

/**
 * neural_fpu_get_damping - 获取阻尼因子 (优化版)
 *
 * @param entropy: 熵增率
 * @return: 阻尼因子
 */
float neural_fpu_get_damping(float entropy);

/**
 * neural_v5_fpu_load_weights - 加载权重到 FPU 缓冲区
 *
 * @param weights: 5x2 权重矩阵
 * @param bias: 2 维偏置
 */
void neural_v5_fpu_load_weights(const float weights[NEURAL_INPUT_DIM][NEURAL_OUTPUT_DIM],
                                const float bias[NEURAL_OUTPUT_DIM]);

/**
 * neural_v5_fpu_load_flat_weights - 从扁平数组加载权重
 */
void neural_v5_fpu_load_flat_weights(const float weights[NEURAL_WEIGHT_CNT],
                                    const float bias[NEURAL_OUTPUT_DIM]);

/**
 * neural_v5_fpu_get_weights - 获取当前权重
 */
void neural_v5_fpu_get_weights(float weights[NEURAL_INPUT_DIM][NEURAL_OUTPUT_DIM],
                               float bias[NEURAL_OUTPUT_DIM]);

/**
 * neural_fpu_clampf - 钳制函数
 */
float neural_fpu_clampf(float x, float min_val, float max_val);

/**
 * neural_v5_fpu_print_weights - 打印权重
 */
void neural_v5_fpu_print_weights(void);

/**
 * neural_v5_fpu_print_timing - 打印 FPU 性能统计
 */
void neural_v5_fpu_print_timing(void);

#ifdef __cplusplus
}
#endif

#endif // NEURAL_V5_FPU_OPTIMIZED_H
