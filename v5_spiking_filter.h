/**
 * v5-Embodied Spiking Filter - 神经形态滤波头文件
 *
 * 文件: v5_spiking_filter.h
 * 版本: v1.0
 * 日期: 2026-02-11
 */

#ifndef V5_SPIKING_FILTER_H
#define V5_SPIKING_FILTER_H

#include <stdint.h>
#include <stdbool.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 配置参数
 * ============================================================================ */

// 脉冲滤波参数
#define SPIKE_SENSITIVITY      10.0f      // 灵敏度
#define SPIKE_WINDOW_SIZE      100        // 脉冲计数窗口

// LIF神经元参数
#define LIF_THRESHOLD          0.8f       // 发放阈值
#define LIF_LEAK               0.95f      // 膜电位泄漏系数
#define LIF_RESET_VOLTAGE      0.0f       // 复位电压
#define LIF_RESISTANCE         1.0f       // 膜电阻

// MPU6050专用参数
#define ACC_THRESHOLD          0.5f
#define ACC_LEAK               0.90f
#define GYRO_THRESHOLD         0.3f
#define GYRO_LEAK              0.92f
#define MAG_THRESHOLD          0.6f
#define MAG_LEAK               0.88f
#define RISK_THRESHOLD         0.4f
#define RISK_LEAK              0.85f

// 历史记录
#define SPIKE_HISTORY_SIZE     32
#define SPIKE_BANK_SIZE        8

/* ============================================================================
 * 类型定义
 * ============================================================================ */

/**
 * LIF神经元 (Leaky Integrate-and-Fire)
 */
typedef struct {
    float threshold;          // 发放阈值
    float reset_voltage;      // 复位电压
    float resistance;         // 膜电阻
    float leak;               // 泄漏系数
    float voltage;            // 当前膜电位
    uint8_t spike;            // 是否发放脉冲
    uint32_t fire_count;      // 发放次数
} lif_neuron_t;

/**
 * 脉冲滤波器
 */
typedef struct {
    lif_neuron_t neurons[2];  // 两个LIF神经元
    float threshold;          // 阈值
    float leak;               // 泄漏系数
    float voltage_history[SPIKE_HISTORY_SIZE];  // 膜电位历史
    uint8_t history_index;    // 历史索引
} spike_filter_t;

/**
 * 脉冲滤波器组 (多通道并行)
 */
typedef struct {
    spike_filter_t filters[SPIKE_BANK_SIZE];
    float threshold;
    float leak;
    float output;
    uint8_t spike_count;
} spike_bank_t;

/**
 * MPU6050专用脉冲滤波器
 */
typedef struct {
    // 各通道
    spike_filter_t acc_x;
    spike_filter_t acc_y;
    spike_filter_t acc_z;
    spike_filter_t gyro_x;
    spike_filter_t gyro_y;
    spike_filter_t gyro_z;
    spike_filter_t magnitude;
    spike_filter_t fall_risk;
    
    // 输出
    float acc_magnitude;
    float gyro_magnitude;
    float fall_risk;
} mpu6050_spike_filter_t;

/* ============================================================================
 * 外部函数声明
 * ============================================================================ */

/**
 * 初始化脉冲滤波器
 */
void v5_spike_filter_init(spike_filter_t *filter, float threshold, float leak);

/**
 * 脉冲滤波更新
 *
 * @param filter: 滤波器状态
 * @param input: 原始输入
 * @param dt: 时间步长 (秒)
 *
 * @return: 脉冲频率 (Hz)
 */
float v5_spike_filter_update(spike_filter_t *filter, float input, float dt);

/**
 * 获取膜电位
 */
float v5_spike_filter_get_voltage(spike_filter_t *filter);

/**
 * 获取脉冲输出 (0/1)
 */
uint8_t v5_spike_filter_get_spike(spike_filter_t *filter);

/**
 * 重置滤波器
 */
void v5_spike_filter_reset(spike_filter_t *filter);

/**
 * 初始化滤波器组
 */
void v5_spike_bank_init(spike_bank_t *bank, float threshold, float leak);

/**
 * 滤波器组更新 (并行)
 */
float v5_spike_bank_update(spike_bank_t *bank, float input, float dt);

/**
 * 初始化MPU6050专用脉冲滤波
 */
void v5_mpu6050_spike_filter_init(mpu6050_spike_filter_t *filter);

/**
 * 更新MPU6050脉冲滤波
 */
void v5_mpu6050_spike_filter_update(mpu6050_spike_filter_t *filter,
                                    float ax, float ay, float az,
                                    float gx, float gy, float gz,
                                    float dt);

/**
 * 获取fall_risk
 */
float v5_mpu6050_spike_filter_get_fall_risk(mpu6050_spike_filter_t *filter);

/**
 * 获取脉冲输出
 */
uint8_t v5_mpu6050_spike_filter_get_spike(mpu6050_spike_filter_t *filter);

/**
 * 打印状态 (调试)
 */
void v5_mpu6050_spike_filter_print(mpu6050_spike_filter_t *filter);

/**
 * 脉冲到PWM转换
 *
 * @param spike_rate: 脉冲频率
 * @param max_rate: 最大频率
 * @param pwm_period: PWM周期
 *
 * @return: PWM占空比 (0 ~ 1)
 */
float v5_spike_to_pwm(float spike_rate, float max_rate, uint32_t pwm_period);

/**
 * 获取膜电位历史
 */
void v5_spike_filter_get_history(spike_filter_t *filter, float *history);

#ifdef __cplusplus
}
#endif

#endif // V5_SPIKING_FILTER_H
