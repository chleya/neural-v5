/**
 * v5-Dashboard DMA Async 头文件
 */

#ifndef V5_DASHBOARD_DMA_H
#define V5_DASHBOARD_DMA_H

#include <stdint.h>
#include <stdbool.h>
#include "stm32f4xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 类型定义
 * ============================================================================ */

typedef enum {
    NOMINAL = 0,
    STRESSED,
    DEGRADED,
    REFLEX
} p6_state_t;

typedef struct {
    uint32_t timestamp;
    p6_state_t p6_state;
    float lambda;
    float threshold;
} p6_dashboard_state_t;

typedef struct {
    uint32_t shadow_updates;
    uint32_t packets_sent;
    uint32_t dma_completes;
    uint32_t skipped;          // DMA忙时跳过
} dashboard_stats_t;

/* ============================================================================
 * 函数声明
 * ============================================================================ */

/**
 * 初始化Dashboard DMA
 */
void v5_dashboard_dma_init(UART_HandleTypeDef *huart);

/**
 * 更新影子存储 (CPU只写)
 */
void v5_dashboard_update_shadow(p6_state_t state, float lambda, float threshold);

/**
 * 触发DMA同步 (异步)
 */
void v5_dashboard_sync_async(void);

/**
 * 获取统计
 */
void v5_dashboard_get_stats(dashboard_stats_t *stats);

/**
 * 计算效率
 */
float v5_dashboard_efficiency(void);

/* ============================================================================
 * DMA完成回调 (由HAL调用)
 * ============================================================================ */

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif // V5_DASHBOARD_DMA_H
