/**
 * v5-Blackbox Cortex-M7 Optimized 头文件
 */

#ifndef V5_BLACKBOX_V2_H
#define V5_BLACKBOX_V2_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量
 * ============================================================================ */

#define BB_HISTORY_SIZE      5
#define BLACKBOX_VERSION     0x0002

/* ============================================================================
 * 数据结构
 * ============================================================================ */

typedef struct {
    uint32_t timestamp;
    float    lambda;
    float    rho;
    float    V_batt;
    float    pitch;
    float    roll;
    float    yaw;
    uint8_t  state;
    uint8_t  last_task;
    uint8_t  cpu_load;
    int8_t   temperature;
    uint8_t  node_active[8];
    float    lambda_max;
    float    weighted_sum;
    uint32_t crc32;
} bb_snapshot_t;

typedef struct {
    uint32_t total_writes;
    uint32_t last_timestamp;
    uint8_t  last_state;
    uint8_t  last_task;
} bb_stats_t;

/* ============================================================================
 * 函数声明
 * ============================================================================ */

/**
 * 初始化黑匣子
 * @return: 0成功, -1失败
 */
int v5_blackbox_init(void);

/**
 * 拍摄快照 (非阻塞)
 * @return: 0成功, -1未初始化, -2忙
 */
int v5_blackbox_snapshot(float lambda, float rho, float V_batt,
                         float pitch, float roll, float yaw,
                         uint8_t state, uint8_t last_task,
                         uint8_t cpu_load, int8_t temperature,
                         uint8_t *node_active,
                         float lambda_max, float weighted_sum);

/**
 * 死前快照 (最高优先级, 立即写入)
 */
void v5_blackbox_last_gasp(float lambda, float rho, float V_batt,
                            float pitch, float roll, float yaw,
                            uint8_t state, uint8_t last_task,
                            uint8_t *node_active,
                            float lambda_max, float weighted_sum,
                            uint32_t error_code);

/**
 * 获取最后快照
 */
bb_snapshot_t v5_blackbox_get_last(void);

/**
 * 导出所有快照
 */
void v5_blackbox_dump(void);

/**
 * 获取统计
 */
void v5_blackbox_get_stats(uint32_t *total, uint32_t *last_time,
                           uint8_t *last_state, uint8_t *last_task);

#ifdef __cplusplus
}
#endif

#endif // V5_BLACKBOX_V2_H
