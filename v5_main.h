/**
 * v5_main.h - Neural-v5 完整集成主循环头文件
 * 
 * 文件: v5_main.h
 * 版本: v1.0
 * 日期: 2026-02-11
 * 
 * ============================================================================
 */

#ifndef V5_MAIN_H
#define V5_MAIN_H

#include <stdint.h>
#include <stdbool.h>
#include "neural_v5.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 主接口
 * ============================================================================ */

/**
 * v5_system_init - 系统初始化
 */
void v5_system_init(void);

/**
 * v5_main_loop - 完整生命循环
 * 
 * 执行周期: 1ms (1000Hz)
 */
void v5_main_loop(void);

/* ============================================================================
 * 调试接口
 * ============================================================================ */

/**
 * v5_debug_heartbeat - 心跳输出
 */
void v5_debug_heartbeat(void);

/**
 * v5_debug_print_status - 完整状态输出
 */
void v5_debug_print_status(void);

/**
 * v5_debug_print_weights - 打印当前权重
 */
void v5_debug_print_weights(void);

#ifdef __cplusplus
}
#endif

#endif // V5_MAIN_H
