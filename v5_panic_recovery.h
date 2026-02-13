/**
 * v5-Embodied Panic Recovery - 崩溃恢复逻辑头文件
 *
 * 文件: v5_panic_recovery.h
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * 紧急程度分级:
 * - GREEN: 正常
 * - YELLOW: 警告
 * - ORANGE: 危险
 * - RED: 危机 (进入假死)
 */

#ifndef V5_PANIC_RECOVERY_H
#define V5_PANIC_RECOVERY_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量定义
 * ============================================================================ */

#define PANIC_LOG_SIZE  64  // 日志条目长度

/* ============================================================================
 * 类型定义
 * ============================================================================ */

/**
 * 崩溃恢复状态
 */
typedef struct {
    // 紧急等级
    uint8_t level;              // 0=GREEN, 1=YELLOW, 2=ORANGE, 3=RED
    
    // 假死状态
    uint8_t in_coma;            // 是否处于假死状态
    char coma_reason[32];       // 进入假死的原因
    
    // 故障标志
    uint8_t imu_missing;        // IMU掉线
    uint8_t servo_overcurrent;  // 舵机过流
    uint8_t cpu_overheat;       // CPU过热
    uint8_t servo_overheat;     // 舵机过热
    uint8_t low_voltage;        // 低电压
    uint8_t watchdog_expired;   // 看门狗超时
    uint8_t dashboard_disconnected;  // Dashboard断开
    uint8_t manual_stop;        // 手动急停
    
    // 传感器数据
    float cpu_temp;             // CPU温度 (℃)
    float servo_temp;           // 舵机温度 (℃)
    float voltage;              // 系统电压 (V)
    
    // 看门狗
    uint32_t last_heartbeat;    // 最后心跳时间
    
    // 统计
    uint32_t panic_count;       // 紧急事件次数
    
    // 日志
    char log[5][PANIC_LOG_SIZE]; // 最近5条日志
    
} panic_state_t;

/**
 * 崩溃恢复配置
 */
typedef struct {
    // IMU配置
    uint16_t imu_timeout_ms;    // IMU超时时间
    uint8_t imu_retry_count;    // 重试次数
    uint16_t imu_retry_delay_ms;// 重试间隔
    
    // 舵机配置
    float servo_current_limit;  // 电流限制 (mA)
    uint16_t servo_stall_time_ms; // 堵转判定时间
    float servo_temp_threshold; // 温度阈值 (℃)
    
    // 系统配置
    float cpu_temp_threshold;   // CPU温度阈值
    float voltage_low_threshold;// 低电压阈值
    float voltage_critical;     // 危机电压
    uint16_t watchdog_timeout_ms;// 看门狗超时
    
} panic_config_t;

/* ============================================================================
 * 外部函数声明
 * ============================================================================ */

/**
 * 初始化崩溃恢复系统
 */
void v5_panic_init(void);

/**
 * 崩溃恢复更新
 *
 * @note: 在主循环中调用
 */
void v5_panic_update(uint32_t now_ms);

/**
 * IMU掉线检测
 */
void v5_panic_imu_check(uint32_t now_ms, bool imu_alive);

/**
 * 舵机过流检测
 */
void v5_panic_servo_check(float current_ma);

/**
 * 温度检测
 */
void v5_panic_temp_check(float cpu_temp, float servo_temp);

/**
 * 电压检测
 */
void v5_panic_voltage_check(float voltage);

/**
 * Dashboard心跳
 */
void v5_panic_heartbeat(uint32_t now_ms);

/**
 * 踢看门狗
 */
void v5_panic_kick(void);

/**
 * 获取紧急等级
 */
uint8_t v5_panic_get_level(void);

/**
 * 获取假死状态
 */
bool v5_panic_in_coma(void);

/**
 * 获取状态
 */
void v5_panic_get_state(panic_state_t *state);

/**
 * 手动触发紧急停止
 */
void v5_panic_emergency_stop(void);

/**
 * 手动恢复
 */
void v5_panic_manual_recover(void);

/**
 * 打印状态 (调试)
 */
void v5_panic_print_status(void);

/**
 * 配置更新
 */
void v5_panic_set_config(panic_config_t *config);

#ifdef __cplusplus
}
#endif

#endif // V5_PANIC_RECOVERY_H
