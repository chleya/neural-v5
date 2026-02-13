/**
 * v5-Safety Polishing 头文件
 */

#ifndef V5_SAFETY_POLISHING_H
#define V5_SAFETY_POLISHING_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量
 * ============================================================================ */

// 看门狗配置
#define TICK_MONITOR_WINDOW    1000
#define TICK_MAX_CYCLES       (800 * CYCLES_PER_MS / 1000)
#define TICK_ALARM_THRESHOLD   0.8f

// 斜率限制配置
#define PWM_SLEW_RATE          500
#define PWM_MIN_DELTA          10

// 心跳超时配置
#define LLM_HEARTBEAT_TIMEOUT  500

/* ============================================================================
 * 类型定义
 * ============================================================================ */

typedef struct {
    /* 看门狗 */
    float duty_cycle;
    uint32_t max_duration;
    uint32_t overruns;
    
    /* 斜率限制 */
    uint32_t slew_count;
    
    /* 心跳超时 */
    uint32_t heartbeat_timeouts;
    
    /* 总问题数 */
    uint32_t total_issues;
} safety_stats_t;

/* ============================================================================
 * 补丁1: 任务看门狗
 * ============================================================================ */

void v5_watchdog_tick_start(void);
void v5_watchdog_tick_end(void);
int v5_watchdog_check_alarm(void);
void v5_watchdog_get_stats(float *duty_cycle, uint32_t *max_duration, 
                          uint32_t *overruns);
void v5_watchdog_print_status(void);
void v5_watchdog_init(void);

/* ============================================================================
 * 补丁2: 斜率限制
 * ============================================================================ */

int16_t v5_slew_rate_limit(int16_t target, int16_t last);
int16_t v5_slew_apply_left(int16_t target);
int16_t v5_slew_apply_right(int16_t target);
void v5_slew_reset(void);
void v5_slew_get_stats(uint32_t *count);
void v5_slew_print_status(void);

/* ============================================================================
 * 补丁3: 心跳超时
 * ============================================================================ */

void v5_heartbeat_init(void);
void v5_heartbeat_update(uint32_t cmd_time);
int v5_heartbeat_check(uint32_t now_ms);
LLM_Command_t v5_heartbeat_get_command(uint32_t now_ms);
void v5_heartbeat_get_stats(uint32_t *timeouts);
void v5_heartbeat_print_status(void);

/* ============================================================================
 * 统一接口
 * ============================================================================ */

void v5_safety_init(void);
void v5_safety_print_all(void);
void v5_safety_get_all_stats(safety_stats_t *stats);

#ifdef __cplusplus
}
#endif

#endif // V5_SAFETY_POLISHING_H
