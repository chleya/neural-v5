/**
 * v5-Metabolism DVFS 头文件
 */

#ifndef V5_METABOLISM_H
#define V5_METABOLISM_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 类型定义
 * ============================================================================ */

typedef struct {
    uint32_t switch_count;
    uint32_t mode_changes;
    uint32_t latency_errors;
    uint32_t emergency_count;
    uint32_t last_switch_time;
    uint32_t last_emergency_time;
} metabolism_stats_t;

/* ============================================================================
 * 常量
 * ============================================================================ */

#define METABOLISM_SLEEP   0   // 168MHz
#define METABOLISM_NORMAL  1   // 336MHz
#define METABOLISM_BOOST   2   // 420MHz

/* ============================================================================
 * 函数声明
 * ============================================================================ */

/**
 * 初始化代谢模块
 */
void v5_metabolism_init(void);

/**
 * 设置代谢模式
 */
void v5_metabolism_set_mode(uint8_t mode);

/**
 * 获取当前模式
 */
uint8_t v5_metabolism_get_mode(void);

/**
 * 获取统计
 */
void v5_metabolism_get_stats(metabolism_stats_t *stats);

/**
 * 紧急关机 (Last Gasp)
 */
void v5_metabolism_emergency_shutdown(void);

/**
 * 打印状态
 */
void v5_metabolism_print_status(void);

#ifdef __cplusplus
}
#endif

#endif // V5_METABOLISM_H
