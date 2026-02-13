/**
 * v5-Blackbox 头文件
 */

#ifndef V5_BLACKBOX_H
#define V5_BLACKBOX_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量
 * ============================================================================ */

#define BB_HISTORY_SIZE      5   // 保存最后5个快照

/* ============================================================================
 * 数据结构
 * ============================================================================ */

typedef struct {
    uint32_t timestamp;        // 时间戳 (ms)
    float lambda;              // λ值
    float pitch;               // 俯仰角 (rad)
    float roll;                // 横滚角 (rad)
    uint8_t state;             // 状态机状态
    uint8_t node_active[8];    // 节点状态
} bb_snapshot_t;

typedef struct {
    uint32_t total_records;     // 总记录数
    uint32_t last_timestamp;    // 最后时间戳
    uint8_t  last_state;       // 最后状态
} bb_stats_t;

/* ============================================================================
 * 函数声明
 * ============================================================================ */

/**
 * 初始化黑匣子
 */
void v5_blackbox_init(void);

/**
 * 保存当前快照
 * @return: 0成功, -1失败
 */
int v5_blackbox_save_snapshot(float lambda, float pitch, float roll,
                              uint8_t state, uint8_t *node_active);

/**
 * 保存崩溃状态 (紧急)
 */
void v5_blackbox_save_crash(float lambda, float pitch, float roll,
                            uint8_t state, uint8_t *node_active,
                            uint32_t error_code);

/**
 * 获取最后快照
 */
bb_snapshot_t v5_blackbox_get_last_snapshot(void);

/**
 * 打印最后5个快照
 */
void v5_blackbox_print_last5(void);

/**
 * 导出完整黑匣子
 */
void v5_blackbox_dump(void);

/**
 * 清空黑匣子
 */
void v5_blackbox_clear(void);

/**
 * 获取统计
 */
void v5_blackbox_get_stats(uint32_t *total, uint32_t *last_time, uint8_t *last_state);

#ifdef __cplusplus
}
#endif

#endif // V5_BLACKBOX_H
