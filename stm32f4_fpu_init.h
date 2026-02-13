/**
 * STM32F4 FPU 初始化头文件
 *
 * 文件: stm32f4_fpu_init.h
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * ============================================================================
 */

#ifndef STM32F4_FPU_INIT_H
#define STM32FPU_INIT_H

#include <stdint.h>
#include <stdbool.h>
#include "stm32f4xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 外部函数声明
 * ============================================================================ */

/**
 * STM32F4_FPU_Init - 初始化 FPU 硬件
 *
 * @note: 必须在 main() 最开头调用
 */
void STM32F4_FPU_Init(void);

/**
 * SystemClock_Config - 配置系统时钟
 *
 * 配置: 168MHz (APB1=42MHz, APB2=84MHz)
 */
void SystemClock_Config(void);

/**
 * Error_Handler - 错误处理
 */
void Error_Handler(void);

/* ============================================================================
 * 性能计时 (用于测量推理耗时)
 * ============================================================================ */

#if defined(DWT_PERIOD_ENABLE)

extern volatile uint32_t g_dwt_cycles;
extern volatile uint32_t g_dwt_inference_count;

/**
 * DWT_Init - 初始化数据观察点 (用于周期测量)
 */
void DWT_Init(void);

/**
 * DWT_Get - 获取周期数
 */
uint32_t DWT_Get(void);

/**
 * DWT_Reset - 重置周期计数
 */
void DWT_Reset(void);

#endif /* DWT_PERIOD_ENABLE */

#ifdef __cplusplus
}
#endif

#endif // STM32F4_FPU_INIT_H
