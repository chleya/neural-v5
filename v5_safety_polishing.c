/**
 * v5-Safety Polishing - 最后三个补丁
 * ==================================
 * 文件: v5_safety_polishing.c
 * 版本: v1.0
 * 日期: 2026-02-12
 *
 * 补丁1: 任务看门狗 (CPU Duty Cycle监测)
 * 补丁2: 斜率限制 (Slew Rate Limiting)
 * 补丁3: 心跳超时 (LLM指令超时保护)
 */

#include "v5_safety_polishing.h"
#include <string.h>

/* ============================================================================
 * 配置
 * ============================================================================ */

// 补丁1: 看门狗配置
#define TICK_MONITOR_WINDOW    1000   // 滑动窗口大小 (ms)
#define TICK_MAX_CYCLES       (800 * CYCLES_PER_MS / 1000)  // 800μs限制
#define TICK_ALARM_THRESHOLD   0.8f   // 80%占用率报警

// 补丁2: 斜率限制配置
#define PWM_SLEW_RATE          500    // 每ms变化不超过500
#define PWM_MIN_DELTA          10     // 忽略微小变化

// 补丁3: 心跳超时配置
#define LLM_HEARTBEAT_TIMEOUT  500    // 500ms超时
#define LLM_MAX_DELAY         1000    // 1秒最大延迟

/* ============================================================================
 * 状态
 * ============================================================================ */

static struct {
    /* 补丁1: 看门狗 */
    uint32_t tick_start_cycles;
    uint32_t tick_end_cycles;
    uint32_t tick_max_duration;
    uint32_t tick_overrun_count;
    uint32_t tick_history[TICK_MONITOR_WINDOW];
    uint32_t tick_history_idx;
    float duty_cycle;
    
    /* 补丁2: 斜率限制 */
    int16_t pwm_last_left;
    int16_t pwm_last_right;
    uint32_t slew_limit_count;
    
    /* 补丁3: 心跳超时 */
    uint32_t last_cmd_time;
    uint32_t heartbeat_timeout_count;
    LLM_Command_t idle_cmd;
    
} g_safety;

/* ============================================================================
 * 补丁1: 任务看门狗
 * ============================================================================ */

/**
 * v5_watchdog_tick_start - Tick开始计时
 */
void v5_watchdog_tick_start(void)
{
    g_safety.tick_start_cycles = DWT_Get();
}

/**
 * v5_watchdog_tick_end - Tick结束计时
 */
void v5_watchdog_tick_end(void)
{
    g_safety.tick_end_cycles = DWT_Get();
    
    uint32_t duration = g_safety.tick_end_cycles - g_safety.tick_start_cycles;
    
    // 更新历史
    g_safety.tick_history[g_safety.tick_history_idx] = duration;
    g_safety.tick_history_idx = (g_safety.tick_history_idx + 1) % TICK_MONITOR_WINDOW;
    
    // 更新统计
    if (duration > g_safety.tick_max_duration) {
        g_safety.tick_max_duration = duration;
    }
    
    if (duration > TICK_MAX_CYCLES) {
        g_safety.tick_overrun_count++;
    }
    
    // 计算平均占用率
    uint32_t total = 0;
    for (int i = 0; i < TICK_MONITOR_WINDOW; i++) {
        total += g_safety.tick_history[i];
    }
    g_safety.duty_cycle = (float)total / (TICK_MONITOR_WINDOW * 1000.0f * CYCLES_PER_MS / 1000.0f);
}

/**
 * v5_watchdog_check_alarm - 检查是否需要报警
 *
 * @return: 1需要报警, 0正常
 */
int v5_watchdog_check_alarm(void)
{
    // CPU占用率超过阈值
    if (g_safety.duty_cycle > TICK_ALARM_THRESHOLD) {
        return 1;
    }
    
    // 发生超时
    if (g_safety.tick_overrun_count > 0) {
        return 1;
    }
    
    return 0;
}

/**
 * v5_watchdog_get_stats - 获取看门狗统计
 */
void v5_watchdog_get_stats(float *duty_cycle, uint32_t *max_duration, 
                          uint32_t *overruns)
{
    *duty_cycle = g_safety.duty_cycle;
    *max_duration = g_safety.tick_max_duration;
    *overruns = g_safety.tick_overrun_count;
}

/**
 * v5_watchdog_print_status - 打印看门狗状态
 */
void v5_watchdog_print_status(void)
{
    printf("\n[Watchdog Status]");
    printf("\n  Duty Cycle: %.2f%% (limit: %.0f%%)", 
           g_safety.duty_cycle * 100.0f, TICK_ALARM_THRESHOLD * 100.0f);
    printf("\n  Max Duration: %.2f us", 
           g_safety.tick_max_duration / (CYCLES_PER_MS / 1000.0f));
    printf("\n  Overruns: %lu", g_safety.tick_overrun_count);
    
    if (v5_watchdog_check_alarm()) {
        printf("\n  WARNING: CPU overload detected!");
    }
}

/* ============================================================================
 * 补丁2: 斜率限制
 * ============================================================================ */

/**
 * v5_slew_rate_limit - 斜率限制器
 *
 * @param target: 目标PWM
 * @param last: 上次PWM
 * @return: 限制后的PWM
 */
int16_t v5_slew_rate_limit(int16_t target, int16_t last)
{
    int32_t delta = (int32_t)target - (int32_t)last;
    
    // 忽略微小变化
    if (abs(delta) < PWM_MIN_DELTA) {
        return last;
    }
    
    // 限制变化率
    int32_t max_delta = PWM_SLEW_RATE;
    if (delta > max_delta) {
        g_safety.slew_limit_count++;
        return (int16_t)(last + max_delta);
    } else if (delta < -max_delta) {
        g_safety.slew_limit_count++;
        return (int16_t)(last - max_delta);
    }
    
    return target;
}

/**
 * v5_slew_apply_left - 应用斜率限制 (左轮)
 */
int16_t v5_slew_apply_left(int16_t target)
{
    int16_t limited = v5_slew_rate_limit(target, g_safety.pwm_last_left);
    g_safety.pwm_last_left = limited;
    return limited;
}

/**
 * v5_slew_apply_right - 应用斜率限制 (右轮)
 */
int16_t v5_slew_apply_right(int16_t target)
{
    int16_t limited = v5_slew_rate_limit(target, g_safety.pwm_last_right);
    g_safety.pwm_last_right = limited;
    return limited;
}

/**
 * v5_slew_reset - 重置斜率限制器
 */
void v5_slew_reset(void)
{
    g_safety.pwm_last_left = 0;
    g_safety.pwm_last_right = 0;
    g_safety.slew_limit_count = 0;
}

/**
 * v5_slew_get_stats - 获取斜率限制统计
 */
void v5_slew_get_stats(uint32_t *count)
{
    *count = g_safety.slew_limit_count;
}

/**
 * v5_slew_print_status - 打印斜率限制状态
 */
void v5_slew_print_status(void)
{
    printf("\n[Slew Rate Limiter Status]");
    printf("\n  Rate Limit Applied: %lu times", g_safety.slew_limit_count);
    printf("\n  Last PWM: L=%d, R=%d", 
           g_safety.pwm_last_left, g_safety.pwm_last_right);
    printf("\n  Max Delta: %d per ms", PWM_SLEW_RATE);
}

/* ============================================================================
 * 补丁3: 心跳超时
 * ============================================================================ */

/**
 * v5_heartbeat_init - 初始化心跳监控
 */
void v5_heartbeat_init(void)
{
    g_safety.last_cmd_time = HAL_GetTick();
    g_safety.heartbeat_timeout_count = 0;
    g_safety.idle_cmd = (LLM_Command_t){
        .vec_x = 0.0f,
        .vec_y = 0.0f,
        .stability = 0.8f,
        .urgency = 0,
        .timestamp = HAL_GetTick(),
        .timeout_ms = LLM_HEARTBEAT_TIMEOUT
    };
}

/**
 * v5_heartbeat_update - 更新心跳时间戳
 */
void v5_heartbeat_update(uint32_t cmd_time)
{
    g_safety.last_cmd_time = cmd_time;
}

/**
 * v5_heartbeat_check - 检查心跳超时
 *
 * @return: 1=超时(使用IDLE), 0=正常
 */
int v5_heartbeat_check(uint32_t now_ms)
{
    if (now_ms - g_safety.last_cmd_time > LLM_HEARTBEAT_TIMEOUT) {
        g_safety.heartbeat_timeout_count++;
        return 1;  // 超时
    }
    return 0;  // 正常
}

/**
 * v5_heartbeat_get_command - 获取安全的指令
 *
 * 如果心跳超时，返回IDLE指令
 */
LLM_Command_t v5_heartbeat_get_command(uint32_t now_ms)
{
    if (v5_heartbeat_check(now_ms)) {
        return g_safety.idle_cmd;
    }
    
    // 返回默认(实际应从LLM模块获取)
    return v5_llm_get_default();
}

/**
 * v5_heartbeat_get_stats - 获取心跳统计
 */
void v5_heartbeat_get_stats(uint32_t *timeouts)
{
    *timeouts = g_safety.heartbeat_timeout_count;
}

/**
 * v5_heartbeat_print_status - 打印心跳状态
 */
void v5_heartbeat_print_status(void)
{
    printf("\n[Heartbeat Monitor Status]");
    printf("\n  Last Cmd Time: %lu ms ago", 
           HAL_GetTick() - g_safety.last_cmd_time);
    printf("\n  Timeout Count: %lu", g_safety.heartbeat_timeout_count);
    printf("\n  Timeout Limit: %d ms", LLM_HEARTBEAT_TIMEOUT);
    
    if (v5_heartbeat_check(HAL_GetTick())) {
        printf("\n  WARNING: LLM heartbeat timeout! Using IDLE mode.");
    }
}

/* ============================================================================
 * 统一初始化
 * ============================================================================ */

/**
 * v5_safety_init - 初始化所有安全补丁
 */
void v5_safety_init(void)
{
    memset(&g_safety, 0, sizeof(g_safety));
    
    v5_watchdog_init();       // 初始化看门狗
    v5_slew_reset();          // 重置斜率限制
    v5_heartbeat_init();      // 初始化心跳
}

/**
 * v5_safety_print_all - 打印所有安全状态
 */
void v5_safety_print_all(void)
{
    printf("\n" "="*60);
    printf("  Safety Polishing Status");
    printf("="*60);
    
    v5_watchdog_print_status();
    v5_slew_print_status();
    v5_heartbeat_print_status();
    
    printf("\n" "="*60);
}

/**
 * v5_safety_get_all_stats - 获取所有统计
 */
void v5_safety_get_all_stats(safety_stats_t *stats)
{
    v5_watchdog_get_stats(&stats->duty_cycle, 
                          &stats->max_duration,
                          &stats->overruns);
    
    v5_slew_get_stats(&stats->slew_count);
    
    v5_heartbeat_get_stats(&stats->heartbeat_timeouts);
    
    stats->total_issues = stats->overruns + stats->slew_count + 
                         stats->heartbeat_timeouts;
}

/* ============================================================================
 * 外部依赖
 * ============================================================================ */

__attribute__((weak))
LLM_Command_t v5_llm_get_default(void)
{
    LLM_Command_t cmd = {
        .vec_x = 0.0f,
        .vec_y = 0.0f,
        .stability = 0.8f,
        .urgency = 0,
        .timestamp = HAL_GetTick(),
        .timeout_ms = 5000
    };
    return cmd;
}

__attribute__((weak))
void v5_watchdog_init(void)
{
    // 初始化看门狗历史
    for (int i = 0; i < TICK_MONITOR_WINDOW; i++) {
        g_safety.tick_history[i] = 0;
    }
    g_safety.tick_history_idx = 0;
}
