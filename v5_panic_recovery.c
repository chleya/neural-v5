/**
 * v5-Embodied Panic Recovery - 崩溃恢复逻辑
 *
 * 文件: v5_panic_recovery.c
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * 功能:
 * - MPU6050掉线检测与恢复
 * - 舵机堵转电流保护
 * - Dashboard求救信号发送
 * - 自我保护"假死"状态
 *
 * 核心理念: "宁可假死，不可真亡"
 *
 * 紧急程度分级:
 * - GREEN: 正常
 * - YELLOW: 警告 (需要关注)
 * - ORANGE: 危险 (降低功耗)
 * - RED: 危机 (进入假死)
 */

#include "v5_panic_recovery.h"
#include "v5_p4_metabolism.h"
#include "v5_dashboard.h"
#include "neural_v5_fpu_optimized.h"
#include <string.h>

/* ============================================================================
 * 紧急程度定义
 * ============================================================================ */

typedef enum {
    PANIC_GREEN = 0,    // 正常
    PANIC_YELLOW,       // 警告
    PANIC_ORANGE,       // 危险
    PANIC_RED          // 危机
} panic_level_t;

/* ============================================================================
 * 内部状态
 * ============================================================================ */

static panic_state_t g_panic_state;

static panic_config_t g_config = {
    // MPU6050配置
    .imu_timeout_ms = 1000,        // IMU超时 (1秒)
    .imu_retry_count = 3,          // 重试次数
    .imu_retry_delay_ms = 100,     // 重试间隔
    
    // 舵机配置
    .servo_current_limit = 800.0f, // 电流限制 (mA)
    .servo_stall_time_ms = 500,    // 堵转判定时间
    .servo_temp_threshold = 60.0f, // 温度阈值 (℃)
    
    // 系统配置
    .cpu_temp_threshold = 70.0f,   // CPU温度阈值
    .voltage_low_threshold = 3.3f, // 低电压阈值
    .voltage_critical = 3.0f,      // 危机电压
    .watchdog_timeout_ms = 2000,   // 看门狗超时
};

/* ============================================================================
 * 内部函数
 * ============================================================================ */

/**
 * 获取当前紧急等级
 */
static panic_level_t get_panic_level(void)
{
    // 检查IMU
    if (g_panic_state.imu_missing) {
        return PANIC_RED;
    }
    
    // 检查电流
    if (g_panic_state.servo_overcurrent) {
        return PANIC_RED;
    }
    
    // 检查温度
    if (g_panic_state.cpu_overheat || g_panic_state.servo_overheat) {
        return PANIC_ORANGE;
    }
    
    // 检查电压
    if (g_panic_state.low_voltage) {
        return PANIC_ORANGE;
    }
    
    // 检查看门狗
    if (g_panic_state.watchdog_expired) {
        return PANIC_RED;
    }
    
    // 检查通信
    if (g_panic_state.dashboard_disconnected) {
        return PANIC_YELLOW;
    }
    
    return PANIC_GREEN;
}

/**
 * 进入假死状态
 */
static void enter_coma_state(void)
{
    g_panic_state.in_coma = 1;
    
    // 停止所有PWM输出
    v5_actuator_stop_all();
    
    // 关闭代谢
    v5_p4_init();  // 重置代谢状态
    
    // 发送求救信号
    dashboard_trigger("PANIC: COMA MODE");
    
    // 记录原因
    g_panic_state.coma_reason[0] = '\0';
    if (g_panic_state.imu_missing) {
        strcpy(g_panic_state.coma_reason, "IMU_TIMEOUT");
    } else if (g_panic_state.servo_overcurrent) {
        strcpy(g_panic_state.coma_reason, "SERVO_OVERCURRENT");
    } else if (g_panic_state.watchdog_expired) {
        strcpy(g_panic_state.coma_reason, "WATCHDOG");
    }
}

/**
 * 恢复假死状态
 */
static void exit_coma_state(void)
{
    if (!g_panic_state.in_coma) {
        return;
    }
    
    g_panic_state.in_coma = 0;
    g_panic_state.imu_missing = 0;
    g_panic_state.servo_overcurrent = 0;
    g_panic_state.watchdog_expired = 0;
    
    dashboard_trigger("PANIC: RECOVERED");
}

/**
 * 记录故障日志
 */
static void log_panic_event(const char *event)
{
    // 移动日志缓冲区
    for (int i = PANIC_LOG_SIZE - 1; i > 0; i--) {
        strcpy(g_panic_state.log[i], g_panic_state.log[i-1]);
    }
    
    // 记录新事件
    uint32_t now = HAL_GetTick();
    snprintf(g_panic_state.log[0], PANIC_LOG_SIZE, "[%06lu] %s", now, event);
    
    g_panic_state.panic_count++;
}

/* ============================================================================
 * 外部函数实现
 * ============================================================================ */

void v5_panic_init(void)
{
    memset(&g_panic_state, 0, sizeof(g_panic_state));
    
    g_panic_state.level = PANIC_GREEN;
    g_panic_state.last_heartbeat = HAL_GetTick();
    
    dashboard_trigger("PANIC: System Ready");
}

void v5_panic_update(uint32_t now_ms)
{
    // 检查假死状态
    if (g_panic_state.in_coma) {
        // 尝试恢复
        if (!g_panic_state.imu_missing && 
            !g_panic_state.servo_overcurrent && 
            !g_panic_state.watchdog_expired) {
            exit_coma_state();
        }
        return;
    }
    
    // 更新紧急等级
    panic_level_t old_level = g_panic_state.level;
    g_panic_state.level = get_panic_level();
    
    // 状态变化通知
    if (g_panic_state.level != old_level) {
        char msg[32];
        const char *level_name[] = {"GREEN", "YELLOW", "ORANGE", "RED"};
        snprintf(msg, sizeof(msg), "PANIC: %s", level_name[g_panic_state.level]);
        dashboard_trigger(msg);
        
        // 降级处理
        if (g_panic_state.level >= PANIC_ORANGE) {
            // 危险: 降低功耗
            v5_p4_update(10, 1.0, 1.0);  // 强制高风险状态
        }
        
        if (g_panic_state.level == PANIC_RED) {
            // 危机: 进入假死
            enter_coma_state();
        }
        
        log_panic_event(msg);
    }
    
    // 更新看门狗
    if (now_ms - g_panic_state.last_heartbeat > g_config.watchdog_timeout_ms) {
        g_panic_state.watchdog_expired = 1;
    }
}

/**
 * IMU掉线检测
 */
void v5_panic_imu_check(uint32_t now_ms, bool imu_alive)
{
    static uint32_t last_valid_time = 0;
    
    if (imu_alive) {
        last_valid_time = now_ms;
        g_panic_state.imu_missing = 0;
    } else {
        if (now_ms - last_valid_time > g_config.imu_timeout_ms) {
            g_panic_state.imu_missing = 1;
            
            if (!g_panic_state.in_coma) {
                dashboard_trigger("PANIC: IMU_TIMEOUT");
                log_panic_event("IMU disconnected");
            }
        }
    }
}

/**
 * 舵机过流检测
 */
void v5_panic_servo_check(float current_ma)
{
    static uint32_t stall_start_time = 0;
    
    if (current_ma > g_config.servo_current_limit) {
        if (stall_start_time == 0) {
            stall_start_time = HAL_GetTick();
        }
        
        // 检查是否持续堵转
        if (HAL_GetTick() - stall_start_time > g_config.servo_stall_time_ms) {
            g_panic_state.servo_overcurrent = 1;
            
            // 停止舵机
            v5_actuator_stop_all();
            
            dashboard_trigger("PANIC: SERVO_STALL");
            log_panic_event("Servo overcurrent");
        }
    } else {
        stall_start_time = 0;
        g_panic_state.servo_overcurrent = 0;
    }
}

/**
 * 温度检测
 */
void v5_panic_temp_check(float cpu_temp, float servo_temp)
{
    g_panic_state.cpu_temp = cpu_temp;
    g_panic_state.servo_temp = servo_temp;
    
    if (cpu_temp > g_config.cpu_temp_threshold) {
        g_panic_state.cpu_overheat = 1;
        dashboard_trigger("PANIC: CPU_OVERHEAT");
    } else {
        g_panic_state.cpu_overheat = 0;
    }
    
    if (servo_temp > g_config.servo_temp_threshold) {
        g_panic_state.servo_overheat = 1;
        dashboard_trigger("PANIC: SERVO_OVERHEAT");
    } else {
        g_panic_state.servo_overheat = 0;
    }
}

/**
 * 电压检测
 */
void v5_panic_voltage_check(float voltage)
{
    g_panic_state.voltage = voltage;
    
    if (voltage < g_config.voltage_critical) {
        g_panic_state.low_voltage = 1;
        
        if (!g_panic_state.in_coma) {
            dashboard_trigger("PANIC: LOW_VOLTAGE");
            log_panic_event("Critical voltage");
        }
    } else if (voltage < g_config.voltage_low_threshold) {
        g_panic_state.low_voltage = 1;
    } else {
        g_panic_state.low_voltage = 0;
    }
}

/**
 * Dashboard心跳
 */
void v5_panic_heartbeat(uint32_t now_ms)
{
    g_panic_state.last_heartbeat = now_ms;
    g_panic_state.watchdog_expired = 0;
}

/**
 * 看门狗踢狗
 */
void v5_panic_kick(void)
{
    g_panic_state.last_heartbeat = HAL_GetTick();
    g_panic_state.watchdog_expired = 0;
}

/**
 * 获取紧急等级
 */
panic_level_t v5_panic_get_level(void)
{
    return g_panic_state.level;
}

/**
 * 获取假死状态
 */
bool v5_panic_in_coma(void)
{
    return g_panic_state.in_coma;
}

/**
 * 获取状态
 */
void v5_panic_get_state(panic_state_t *state)
{
    memcpy(state, &g_panic_state, sizeof(panic_state_t));
}

/**
 * 手动触发紧急停止
 */
void v5_panic_emergency_stop(void)
{
    g_panic_state.manual_stop = 1;
    enter_coma_state();
    dashboard_trigger("PANIC: MANUAL_STOP");
    log_panic_event("Manual emergency stop");
}

/**
 * 手动恢复
 */
void v5_panic_manual_recover(void)
{
    g_panic_state.manual_stop = 0;
    g_panic_state.imu_missing = 0;
    g_panic_state.servo_overcurrent = 0;
    g_panic_state.watchdog_expired = 0;
    exit_coma_state();
}

/**
 * 打印状态 (调试)
 */
void v5_panic_print_status(void)
{
    const char *level_name[] = {"GREEN", "YELLOW", "ORANGE", "RED"};
    
    printf("\n[PANIC Status]\n");
    printf("  Level: %s\n", level_name[g_panic_state.level]);
    printf("  Coma: %s\n", g_panic_state.in_coma ? "YES" : "NO");
    printf("  Panic Count: %lu\n", g_panic_state.panic_count);
    
    if (g_panic_state.in_coma) {
        printf("  Reason: %s\n", g_panic_state.coma_reason);
    }
    
    printf("\n[Sensors]\n");
    printf("  IMU Missing: %s\n", g_panic_state.imu_missing ? "YES" : "NO");
    printf("  Servo Overcurrent: %s\n", g_panic_state.servo_overcurrent ? "YES" : "NO");
    printf("  CPU Overheat: %s (%.1f℃)\n", 
           g_panic_state.cpu_overheat ? "YES" : "NO", 
           g_panic_state.cpu_temp);
    printf("  Servo Overheat: %s (%.1f℃)\n", 
           g_panic_state.servo_overheat ? "YES" : "NO",
           g_panic_state.servo_temp);
    printf("  Low Voltage: %s (%.2fV)\n", 
           g_panic_state.low_voltage ? "YES" : "NO",
           g_panic_state.voltage);
    
    printf("\n[Latest Events]\n");
    for (int i = 0; i < 5; i++) {
        if (strlen(g_panic_state.log[i]) > 0) {
            printf("  %s\n", g_panic_state.log[i]);
        }
    }
}

/**
 * 配置更新
 */
void v5_panic_set_config(panic_config_t *config)
{
    memcpy(&g_config, config, sizeof(panic_config_t));
}

/* ============================================================================
 * 使用示例
 * ============================================================================ */

/*
 * // main.c - 完整的崩溃恢复集成
 *
 * #include "v5_panic_recovery.h"
 * #include "v5_p4_metabolism.h"
 * #include "v5_dashboard.h"
 *
 * panic_config_t panic_config = {
 *     .imu_timeout_ms = 1000,
 *     .servo_current_limit = 800.0f,
 *     .voltage_critical = 3.0f,
 * };
 *
 * int main(void)
 * {
 *     HAL_Init();
 *     SystemClock_Config();
 *     MX_I2C1_Init();
 *     MX_UART1_Init();
 *
 *     // 初始化
 *     v5_panic_init();
 *     v5_panic_set_config(&panic_config);
 *
 *     while (1) {
 *         uint32_t now = HAL_GetTick();
 *
 *         // 1. IMU检查
 *         uint8_t who_am_i;
 *         if (mpu6050_read_reg(0x75, &who_am_i) == 0) {
 *             v5_panic_imu_check(now, false);
 *         } else {
 *             v5_panic_imu_check(now, true);
 *         }
 *
 *         // 2. 电流检查
 *         float current = read_servo_current();
 *         v5_panic_servo_check(current);
 *
 *         // 3. 温度检查
 *         v5_panic_temp_check(read_cpu_temp(), read_servo_temp());
 *
 *         // 4. 电压检查
 *         v5_panic_voltage_check(read_voltage());
 *
 *         // 5. Dashboard心跳
 *         v5_panic_heartbeat(now);
 *
 *         // 6. 崩溃恢复更新
 *         v5_panic_update(now);
 *
 *         // 7. 发送Dashboard数据
 *         dashboard_tick(now);
 *
 *         HAL_Delay(10);
 *     }
 * }
 */

/*
 * // Python Dashboard显示PANIC状态
 *
 * # 在v5_live_dashboard.py中添加:
 *
 * def update_panic_status(self, state):
 *     # 紧急等级颜色
 *     colors = {0: 'green', 1: 'yellow', 2: 'orange', 3: 'red'}
 *     color = colors.get(state.level, 'gray')
 *
 *     # 状态文本
 *     status = f"PANIC: {color.upper()}"
 *     if state.in_coma:
 *         status += f"\nCOMA: {state.coma_reason}"
 *
 *     # 显示
 *     self.panic_label.config(text=status, bg=color)
 */
