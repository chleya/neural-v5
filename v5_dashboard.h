/**
 * v5-Embodied Dashboard通信模块头文件
 *
 * 文件: v5_dashboard.h
 * 版本: v1.0
 * 日期: 2026-02-11
 */

#ifndef V5_DASHBOARD_H
#define V5_DASHBOARD_H

#include <stdint.h>
#include <stdbool.h>
#include "neural_v5_types.h"
#include "stm32f4xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 配置
 * ============================================================================ */

#define DASHBOARD_BUFFER_SIZE    64

/* ============================================================================
 * 外部函数声明
 * ============================================================================ */

/**
 * 初始化Dashboard通信
 *
 * @param huart: UART句柄
 */
void dashboard_init(UART_HandleTypeDef *huart);

/**
 * 设置发送频率
 *
 * @param interval_ms: 发送间隔 (毫秒)
 */
void dashboard_set_interval(uint32_t interval_ms);

/**
 * 发送状态包
 *
 * @param state: 感知状态
 * @param control: 控制输出
 */
void dashboard_send_state(neural_state_t *state, neural_control_t *control);

/**
 * 发送权重包
 */
void dashboard_send_weights(float weights[NEURAL_WEIGHT_CNT]);

/**
 * 发送代谢包
 */
void dashboard_send_metabolism(void);

/**
 * 发送神经形态包
 */
void dashboard_send_spiking(spike_filter_t *filter);

/**
 * Dashboard周期性更新
 *
 * @note: 在main_loop中调用
 */
void dashboard_tick(uint32_t now_ms);

/**
 * Dashboard事件触发
 *
 * @note: 当重要事件发生时调用
 */
void dashboard_trigger(const char *event);

#ifdef __cplusplus
}
#endif

#endif // V5_DASHBOARD_H
