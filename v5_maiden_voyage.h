/**
 * v5-Embodied Maiden Voyage - STM32首航模块头文件
 */

#ifndef V5_MAIDEN_VOYAGE_H
#define V5_MAIDEN_VOYAGE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 外部函数声明
 * ============================================================================ */

/**
 * 发送IMU数据包
 */
void maiden_send_imu_packet(float ax, float ay, float az, float lr, float entropy);

/**
 * 首航主循环 (100Hz)
 */
void maiden_tick(uint32_t now_ms);

/**
 * 获取发送包数
 */
uint32_t maiden_get_packet_count(void);

/**
 * 重置
 */
void maiden_reset(void);

/**
 * 开始压测
 */
void maiden_start_stress_test(void);

/**
 * 结束压测
 */
void maiden_end_stress_test(void);

#ifdef __cplusplus
}
#endif

#endif // V5_MAIDEN_VOYAGE_H
