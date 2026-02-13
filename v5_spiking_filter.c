/**
 * v5-Embodied Spiking Filter - 神经形态滤波
 *
 * 文件: v5_spiking_filter.c
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * 核心理念: 脉冲神经网络 (Spiking Neural Network)
 *
 * 生物启示:
 * - 生物神经元不是持续放电，而是累积膜电位后发放脉冲
 * - 脉冲频率编码信息强度 (Rate Coding)
 * - 脉冲时序编码信息相位 (Temporal Coding)
 *
 * 相比传统IIR/FIR滤波器:
 * - 更像生物神经系统
 * - 对噪声有天然的阈值过滤
 * - 脉冲输出可直接驱动PWM (无需DA转换)
 *
 * 应用场景:
 * - MPU6050数据滤波 (替代互补滤波)
 * - 超声波距离滤波
 * - 传感器融合
 */

#include "v5_spiking_filter.h"
#include <math.h>
#include <string.h>

/* ============================================================================
 * LIF神经元 (Leaky Integrate-and-Fire)
 * ============================================================================ */

/**
 * LIF神经元更新
 *
 * @param neuron: 神经元状态
 * @param input: 输入电流
 * @param dt: 时间步长 (秒)
 *
 * 公式:
 *   dV/dt = (-V + R*I) / τ
 *   if V > V_th: 发放脉冲, V = V_reset
 */
static void lif_update(lif_neuron_t *neuron, float input, float dt)
{
    // 膜电位衰减 (Leak)
    neuron->voltage *= neuron->leak;
    
    // 积分 (Integrate)
    neuron->voltage += input * dt * neuron->resistance;
    
    // 发放检测 (Fire)
    if (neuron->voltage > neuron->threshold) {
        neuron->spike = 1;
        neuron->voltage = neuron->reset_voltage;
        neuron->fire_count += 1;
    } else {
        neuron->spike = 0;
    }
}

/* ============================================================================
 * 脉冲滤波器实现
 * ============================================================================ */

void v5_spike_filter_init(spike_filter_t *filter, float threshold, float leak)
{
    memset(filter, 0, sizeof(spike_filter_t));
    
    filter->threshold = threshold;
    filter->leak = leak;
    
    // 初始化LIF神经元
    filter->neurons[0].threshold = threshold;
    filter->neurons[0].reset_voltage = 0.0f;
    filter->neurons[0].resistance = 1.0f;
    filter->neurons[0].leak = leak;
    filter->neurons[0].voltage = 0.0f;
    filter->neurons[0].spike = 0;
    filter->neurons[0].fire_count = 0;
    
    filter->neurons[1].threshold = threshold * 0.8f;
    filter->neurons[1].reset_voltage = 0.0f;
    filter->neurons[1].resistance = 1.0f;
    filter->neurons[1].leak = leak;
    filter->neurons[1].voltage = 0.0f;
    filter->neurons[1].spike = 0;
    filter->neurons[1].fire_count = 0;
    
    // 初始化膜电位历史
    for (int i = 0; i < SPIKE_HISTORY_SIZE; i++) {
        filter->voltage_history[i] = 0.0f;
    }
    filter->history_index = 0;
}

/**
 * 脉冲滤波更新
 *
 * @param filter: 滤波器状态
 * @param input: 原始输入
 * @param dt: 时间步长
 *
 * @return: 脉冲频率 (Hz) 或 平滑值
 */
float v5_spike_filter_update(spike_filter_t *filter, float input, float dt)
{
    // 1. 将输入转换为"电流"
    float current = input * SPIKE_SENSITIVITY;
    
    // 2. LIF神经元更新
    lif_update(&filter->neurons[0], current, dt);
    
    // 3. 发放计数 -> 频率估计
    float fire_rate = filter->neurons[0].fire_count / SPIKE_WINDOW_SIZE;
    
    // 4. 膜电位历史
    filter->voltage_history[filter->history_index] = filter->neurons[0].voltage;
    filter->history_index = (filter->history_index + 1) % SPIKE_HISTORY_SIZE;
    
    return fire_rate;
}

/**
 * 获取膜电位 (用于调试)
 */
float v5_spike_filter_get_voltage(spike_filter_t *filter)
{
    return filter->neurons[0].voltage;
}

/**
 * 获取脉冲输出 (0/1)
 */
uint8_t v5_spike_filter_get_spike(spike_filter_t *filter)
{
    return filter->neurons[0].spike;
}

/**
 * 重置滤波器
 */
void v5_spike_filter_reset(spike_filter_t *filter)
{
    filter->neurons[0].voltage = 0.0f;
    filter->neurons[0].fire_count = 0;
    filter->neurons[0].spike = 0;
    
    filter->neurons[1].voltage = 0.0f;
    filter->neurons[1].fire_count = 0;
    filter->neurons[1].spike = 0;
    
    for (int i = 0; i < SPIKE_HISTORY_SIZE; i++) {
        filter->voltage_history[i] = 0.0f;
    }
}

/* ============================================================================
 * 脉冲滤波器组 (多通道)
 * ============================================================================ */

void v5_spike_bank_init(spike_bank_t *bank, float threshold, float leak)
{
    for (int i = 0; i < SPIKE_BANK_SIZE; i++) {
        v5_spike_filter_init(&bank->filters[i], threshold, leak);
    }
    bank->threshold = threshold;
    bank->leak = leak;
}

float v5_spike_bank_update(spike_bank_t *bank, float input, float dt)
{
    // 并行更新所有滤波器
    float sum = 0.0f;
    uint8_t spike_count = 0;
    
    for (int i = 0; i < SPIKE_BANK_SIZE; i++) {
        float rate = v5_spike_filter_update(&bank->filters[i], input, dt);
        sum += rate;
        spike_count += bank->filters[i].neurons[0].spike;
    }
    
    bank->output = sum / SPIKE_BANK_SIZE;
    bank->spike_count = spike_count;
    
    return bank->output;
}

/* ============================================================================
 * MPU6050专用脉冲滤波器
 * ============================================================================ */

void v5_mpu6050_spike_filter_init(mpu6050_spike_filter_t *filter)
{
    // 加速度计通道
    v5_spike_filter_init(&filter->acc_x, ACC_THRESHOLD, ACC_LEAK);
    v5_spike_filter_init(&filter->acc_y, ACC_THRESHOLD, ACC_LEAK);
    v5_spike_filter_init(&filter->acc_z, ACC_THRESHOLD, ACC_LEAK);
    
    // 陀螺仪通道
    v5_spike_filter_init(&filter->gyro_x, GYRO_THRESHOLD, GYRO_LEAK);
    v5_spike_filter_init(&filter->gyro_y, GYRO_THRESHOLD, GYRO_LEAK);
    v5_spike_filter_init(&filter->gyro_z, GYRO_THRESHOLD, GYRO_LEAK);
    
    // 融合通道
    v5_spike_filter_init(&filter->magnitude, MAG_THRESHOLD, MAG_LEAK);
    v5_spike_filter_init(&filter->fall_risk, RISK_THRESHOLD, RISK_LEAK);
    
    // 状态
    filter->acc_magnitude = 1.0f;
    filter->gyro_magnitude = 0.0f;
    filter->fall_risk = 0.0f;
}

void v5_mpu6050_spike_filter_update(mpu6050_spike_filter_t *filter,
                                    float ax, float ay, float az,
                                    float gx, float gy, float gz,
                                    float dt)
{
    // 更新各通道
    v5_spike_filter_update(&filter->acc_x, ax, dt);
    v5_spike_filter_update(&filter->acc_y, ay, dt);
    v5_spike_filter_update(&filter->acc_z, az, dt);
    
    v5_spike_filter_update(&filter->gyro_x, gx, dt);
    v5_spike_filter_update(&filter->gyro_y, gy, dt);
    v5_spike_filter_update(&filter->gyro_z, gz, dt);
    
    // 计算幅值 (使用脉冲频率)
    float acc_rate = (v5_spike_filter_get_voltage(&filter->acc_x) +
                     v5_spike_filter_get_voltage(&filter->acc_y) +
                     v5_spike_filter_get_voltage(&filter->acc_z)) / 3.0f;
    
    float gyro_rate = (v5_spike_filter_get_voltage(&filter->gyro_x) +
                      v5_spike_filter_get_voltage(&filter->gyro_y) +
                      v5_spike_filter_get_voltage(&filter->gyro_z)) / 3.0f;
    
    // 平滑幅值
    filter->acc_magnitude = 0.9f * filter->acc_magnitude + 0.1f * (1.0f + acc_rate);
    filter->gyro_magnitude = 0.9f * filter->gyro_magnitude + 0.1f * gyro_rate;
    
    // 计算fall_risk
    float risk = 0.0f;
    
    // 加速度异常
    if (filter->acc_magnitude > 1.3f) {
        risk += (filter->acc_magnitude - 1.0f) * 0.5f;
    }
    
    // 陀螺仪角速度
    if (filter->gyro_magnitude > 2.0f) {
        risk += (filter->gyro_magnitude - 2.0f) * 0.2f;
    }
    
    // 钳制
    risk = fmaxf(0.0f, fminf(1.0f, risk));
    
    // 更新fall_risk通道
    v5_spike_filter_update(&filter->fall_risk, risk, dt);
    filter->fall_risk = risk;
}

float v5_mpu6050_spike_filter_get_fall_risk(mpu6050_spike_filter_t *filter)
{
    return filter->fall_risk;
}

uint8_t v5_mpu6050_spike_filter_get_spike(mpu6050_spike_filter_t *filter)
{
    // 任一通道发放脉冲即返回1
    return (v5_spike_filter_get_spike(&filter->acc_x) ||
            v5_spike_filter_get_spike(&filter->acc_y) ||
            v5_spike_filter_get_spike(&filter->acc_z) ||
            v5_spike_filter_get_spike(&filter->fall_risk));
}

void v5_mpu6050_spike_filter_print(mpu6050_spike_filter_t *filter)
{
    printf("[SpikeFilter] AccMag=%.2f | GyroMag=%.2f | FallRisk=%.2f | Spike=%d\n",
           filter->acc_magnitude,
           filter->gyro_magnitude,
           filter->fall_risk,
           v5_mpu6050_spike_filter_get_spike(filter));
}

/* ============================================================================
 * 辅助函数
 * ============================================================================ */

/**
 * 脉冲到PWM转换
 *
 * @param spike_rate: 脉冲频率 (0 ~ max_rate)
 * @param pwm_period: PWM周期
 *
 * @return: PWM占空比 (0 ~ 1)
 *
 * @note: 脉冲频率越高，PWM占空比越高
 */
float v5_spike_to_pwm(float spike_rate, float max_rate, uint32_t pwm_period)
{
    float duty = spike_rate / max_rate;
    duty = fmaxf(0.0f, fminf(1.0f, duty));
    return duty;
}

/**
 * 膜电位历史输出
 */
void v5_spike_filter_get_history(spike_filter_t *filter, float *history)
{
    for (int i = 0; i < SPIKE_HISTORY_SIZE; i++) {
        history[i] = filter->voltage_history[i];
    }
}

/* ============================================================================
 * 使用示例
 * ============================================================================ */

/*
 * // main.c - MPU6050 + 脉冲滤波
 *
 * #include "mpu6050_minimal.h"
 * #include "v5_spiking_filter.h"
 *
 * mpu6050_spike_filter_t spike_filter;
 * uint32_t last_time = 0;
 *
 * int main(void)
 * {
 *     HAL_Init();
 *     SystemClock_Config();
 *     MX_I2C1_Init();
 *
 *     // 初始化MPU6050
 *     mpu6050_init();
 *
 *     // 初始化脉冲滤波
 *     v5_mpu6050_spike_filter_init(&spike_filter);
 *
 *     while (1) {
 *         uint32_t now = HAL_GetTick();
 *         float dt = (now - last_time) / 1000.0f;
 *         last_time = now;
 *
 *         // 读取MPU6050
 *         float ax, ay, az, gx, gy, gz;
 *         mpu6050_read_all(&ax, &ay, &az, &gx, &gy, &gz);
 *
 *         // 脉冲滤波
 *         v5_mpu6050_spike_filter_update(&spike_filter, ax, ay, az, gx, gy, gz, dt);
 *
 *         // 获取fall_risk
 *         float risk = v5_mpu6050_spike_filter_get_fall_risk(&spike_filter);
 *
 *         // 获取脉冲输出 (可用于驱动LED)
 *         uint8_t spike = v5_mpu6050_spike_filter_get_spike(&spike_filter);
 *         HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, spike ? GPIO_PIN_SET : GPIO_PIN_RESET);
 *
 *         // 构造v5状态
 *         neural_state_t state = {
 *             .sensor_variance = spike_filter.gyro_magnitude,
 *             .fall_risk_trend = risk,
 *             .balance_margin = 1.0f - risk,
 *             ...
 *         };
 *
 *         HAL_Delay(10);
 *     }
 * }
 */
