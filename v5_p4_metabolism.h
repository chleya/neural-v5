/**
 * v5-Embodied P4: 本能与涌现 - 代谢引擎头文件
 *
 * 文件: v5_p4_metabolism.h
 * 版本: v1.0
 * 日期: 2026-02-11
 */

#ifndef V5_P4_METABOLISM_H
#define V5_P4_METABOLISM_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 类型定义
 * ============================================================================ */

typedef enum {
    SLEEP_MODE = 0,   // 睡眠模式 (10Hz)
    NORMAL_MODE,      // 正常模式 (100Hz)
    BOOST_MODE        // 爆发模式 (1000Hz)
} system_clock_mode_t;

/**
 * P4状态结构
 */
typedef struct {
    // 代谢参数
    float metabolism_rate;         // 代谢率 (0.1 ~ 10.0)
    float energy;                  // 能量池 (0 ~ 1)
    
    // 痛觉
    uint8_t in_pain;               // 是否处于痛觉状态
    float pain_threshold;          // 痛觉阈值
    
    // 疲劳
    float fatigue;                 // 疲劳度 (0 ~ 1)
    float activity_level;          // 活动量
    float stiffness_threshold;     // 刚度阈值
    
    // 好奇心
    float curiosity_bias;          // 好奇心偏置
    uint16_t boredom_timer;        // 无聊计时器
    
    // 权重调制
    float obstacle_multiplier;     // 障碍权重乘数
    
    // 统计
    uint32_t time_ms;              // 运行时间
    uint32_t inference_calls;      // 推理调用次数
} p4_state_t;

/* ============================================================================
 * 外部函数声明
 * ============================================================================ */

/**
 * P4初始化
 */
void v5_p4_init(void);

/**
 * P4更新
 *
 * @param dt_ms: 时间步长 (ms)
 * @param fall_risk: 摔倒风险 (0 ~ 1)
 * @param sensor_variance: 传感器方差
 */
void v5_p4_update(uint32_t dt_ms, float fall_risk, float sensor_variance);

/**
 * 获取P4状态
 */
void v5_p4_get_state(p4_state_t *state);

/**
 * 获取刚度乘数
 */
float v5_p4_get_stiffness_multiplier(void);

/**
 * 获取障碍权重
 */
float v5_p4_get_obstacle_weight(void);

/**
 * 打印状态 (调试)
 */
void v5_p4_print_status(void);

/**
 * 节律分频器 (用户要求)
 *
 * @param arousal: 觉醒度
 */
void v5_metabolism_tick(float arousal);

/**
 * 设置系统时钟模式
 */
void v5_set_system_clock(system_clock_mode_t mode);

#ifdef __cplusplus
}
#endif

#endif // V5_P4_METABOLISM_H
