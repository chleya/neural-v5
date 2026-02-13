/**
 * v5-Dashboard DMA Async - 异步代谢通信
 * ======================================
 * 文件: v5_dashboard_dma.c
 * 版本: v1.0
 * 日期: 2026-02-12
 *
 * 核心理念: 影子存储 + DMA自动同步
 * CPU只写状态，DMA自动发送，不等待
 */

#include "v5_dashboard_dma.h"
#include <string.h>

/* ============================================================================
 * 配置
 * ============================================================================ */

#define DASHBOARD_BUF_SIZE     64
#define DASHBOARD_PACKET_SIZE  16

/* ============================================================================
 * 状态
 * ============================================================================ */

static DMA_TypeDef *dma_instance = DMA2;  // USART1 TX通常用DMA2

// 影子存储 (CPU只写这里)
static p6_dashboard_state_t g_shadow_state;

// 环形缓冲 (DMA自动扫)
static uint8_t g_tx_buffer[DASHBOARD_BUF_SIZE];
static volatile uint8_t g_tx_index = 0;
static volatile uint8_t g_dma_busy = 0;

// UART句柄 (外部传入)
static UART_HandleTypeDef *g_huart = NULL;

// 统计
static dashboard_stats_t g_stats;

/* ============================================================================
 * 影子存储更新 (零拷贝)
 * ============================================================================ */

/**
 * v5_dashboard_update_shadow - CPU只更新影子
 * @note: 无锁, 无等待, 原子操作
 */
void v5_dashboard_update_shadow(p6_state_t state, float lambda, float threshold)
{
    // 直接写入影子存储 (原子操作)
    g_shadow_state.timestamp = HAL_GetTick();
    g_shadow_state.p6_state = state;
    g_shadow_state.lambda = lambda;
    g_shadow_state.threshold = threshold;
    
    // 统计
    g_stats.shadow_updates++;
}

/**
 * v5_dashboard_sync_async - 触发DMA同步
 * @note: 异步, 不等待DMA完成
 */
void v5_dashboard_sync_async(void)
{
    // 如果DMA忙, 跳过本次发送 (保本能层RT)
    if (g_dma_busy) {
        g_stats.skipped++;
        return;
    }
    
    // 1. 构造包 (从影子读取)
    uint8_t *buf = &g_tx_buffer[g_tx_index * DASHBOARD_PACKET_SIZE];
    
    buf[0] = 0xAA;                          // HEAD
    buf[1] = 0x07;                          // TYPE=P6状态
    buf[2] = g_shadow_state.p6_state;        // 状态
    *(float*)&buf[3] = g_shadow_state.lambda;    // λ
    *(float*)&buf[7] = g_shadow_state.threshold; // 阈值
    *(float*)&buf[11] = g_shadow_state.timestamp; // 时间戳
    
    // 校验和 (XOR)
    uint8_t checksum = 0;
    for (int i = 1; i < 15; i++) {
        checksum ^= buf[i];
    }
    buf[15] = checksum;
    
    // 2. 触发DMA (异步)
    g_dma_busy = 1;
    HAL_UART_Transmit_DMA(g_huart, buf, DASHBOARD_PACKET_SIZE);
    
    // 3. 更新索引 (环形)
    g_tx_index = (g_tx_index + 1) % DASHBOARD_BUF_SIZE;
    
    g_stats.packets_sent++;
}

/* ============================================================================
 * DMA完成回调 (硬件中断触发)
 * ============================================================================ */

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == g_huart) {
        g_dma_busy = 0;  // 血液循环完成
        g_stats.dma_completes++;
    }
}

/* ============================================================================
 * 初始化
 * ============================================================================ */

void v5_dashboard_dma_init(UART_HandleTypeDef *huart)
{
    g_huart = huart;
    
    memset(&g_shadow_state, 0, sizeof(g_shadow_state));
    memset(&g_tx_buffer, 0, sizeof(g_tx_buffer));
    memset(&g_stats, 0, sizeof(g_stats));
    
    g_tx_index = 0;
    g_dma_busy = 0;
    
    // 初始同步
    g_shadow_state.p6_state = NOMINAL;
    g_shadow_state.lambda = 0.0f;
    g_shadow_state.threshold = 1.0f;
    
    // 开启DMA (如果需要)
    // HAL_DMA_Start_IT(...)
}

/* ============================================================================
 * 统计
 * ============================================================================ */

void v5_dashboard_get_stats(dashboard_stats_t *stats)
{
    memcpy(stats, &g_stats, sizeof(dashboard_stats_t));
}

float v5_dashboard_efficiency(void)
{
    if (g_stats.packets_sent == 0) return 1.0f;
    return 1.0f - (float)g_stats.skipped / (float)g_stats.packets_sent;
}
