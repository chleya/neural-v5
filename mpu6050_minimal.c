/**
 * MPU6050 极简I2C驱动 - v5-Embodied专用
 *
 * 文件: mpu6050_minimal.c
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * 功能:
 * - I2C通信 (400kHz)
 * - 加速度计/陀螺仪读取
 * - fall_risk计算
 * - 姿态估算
 *
 * 硬件: STM32F407VE + MPU6050
 * I2C1: SCL=PB6, SDA=PB7
 */

#include "mpu6050_minimal.h"
#include "stm32f4xx_hal.h"
#include <math.h>

/* ============================================================================
 * I2C配置 (根据实际硬件调整)
 * ============================================================================ */

#define MPU6050_I2C             I2C1
#define MPU6050_ADDR            0x68  // AD0接GND
#define MPU6050_TIMEOUT         1000  // ms

/* ============================================================================
 * 内部变量
 * ============================================================================ */

// 加速度计原始数据
static int16_t acc_raw[3];

// 陀螺仪原始数据  
static int16_t gyro_raw[3];

// 校准偏移
static float acc_offset[3] = {0, 0, 0};
static float gyro_offset[3] = {0, 0, 0};

// 姿态角 (弧度)
static float attitude[3] = {0, 0, 0};

// fall_risk (0~1)
static float fall_risk = 0.0f;

// 滤波后的加速度幅值
static float acc_magnitude = 1.0f;

/* ============================================================================
 * I2C基础操作
 * ============================================================================ */

/**
 * I2C写寄存器
 */
static uint8_t mpu6050_write_reg(uint8_t reg, uint8_t data)
{
    uint8_t buf[2] = {reg, data};
    
    if (HAL_I2C_Master_Transmit(&MPU6050_I2C, MPU6050_ADDR << 1, 
                                 buf, 2, MPU6050_TIMEOUT) != HAL_OK) {
        return 0;
    }
    return 1;
}

/**
 * I2C读寄存器
 */
static uint8_t mpu6050_read_reg(uint8_t reg, uint8_t *data)
{
    if (HAL_I2C_Master_Transmit(&MPU6050_I2C, MPU6050_ADDR << 1, 
                                 &reg, 1, MPU6050_TIMEOUT) != HAL_OK) {
        return 0;
    }
    
    if (HAL_I2C_Master_Receive(&MPU6050_I2C, MPU6050_ADDR << 1 | 0x01, 
                                data, 1, MPU6050_TIMEOUT) != HAL_OK) {
        return 0;
    }
    return 1;
}

/**
 * 连续读多个寄存器
 */
static uint8_t mpu6050_read_regs(uint8_t reg, uint8_t *data, uint8_t len)
{
    if (HAL_I2C_Master_Transmit(&MPU6050_I2C, MPU6050_ADDR << 1, 
                                 &reg, 1, MPU6050_TIMEOUT) != HAL_OK) {
        return 0;
    }
    
    if (HAL_I2C_Master_Receive(&MPU6050_I2C, MPU6050_ADDR << 1 | 0x01, 
                                data, len, MPU6050_TIMEOUT) != HAL_OK) {
        return 0;
    }
    return 1;
}

/* ============================================================================
 * 初始化
 * ============================================================================ */

/**
 * MPU6050初始化
 *
 * @return: 0=成功, 1=失败
 */
uint8_t mpu6050_init(void)
{
    uint8_t who_am_i;
    
    // 1. 检查WHO_AM_I
    if (!mpu6050_read_reg(0x75, &who_am_i)) {
        return 1;
    }
    if (who_am_i != 0x68) {
        return 1;  // 设备ID错误
    }
    
    // 2. 唤醒MPU6050
    mpu6050_write_reg(0x6B, 0x00);  // 解除睡眠
    
    // 3. 配置加速度计量程 (±2g)
    mpu6050_write_reg(0x1C, 0x00);
    
    // 4. 配置陀螺仪量程 (±250°/s)
    mpu6050_write_reg(0x1B, 0x00);
    
    // 5. 配置采样率 (100Hz)
    mpu6050_write_reg(0x19, 99);  // 100Hz = 8kHz / (1 + 99)
    
    return 0;
}

/**
 * 校准 (静止时调用)
 *
 * @note: 保持传感器静止至少2秒
 */
void mpu6050_calibrate(uint16_t samples)
{
    int32_t acc_sum[3] = {0, 0, 0};
    int32_t gyro_sum[3] = {0, 0, 0};
    uint8_t data[6];
    
    // 采集样本
    for (uint16_t i = 0; i < samples; i++) {
        mpu6050_read_regs(0x3B, data, 6);
        acc_sum[0] += (int16_t)(data[0] << 8 | data[1]);
        acc_sum[1] += (int16_t)(data[2] << 8 | data[3]);
        acc_sum[2] += (int16_t)(data[4] << 8 | data[5]);
        
        mpu6050_read_regs(0x43, data, 6);
        gyro_sum[0] += (int16_t)(data[0] << 8 | data[1]);
        gyro_sum[1] += (int16_t)(data[2] << 8 | data[3]);
        gyro_sum[2] += (int16_t)(data[4] << 8 | data[5]);
        
        HAL_Delay(10);
    }
    
    // 计算偏移
    acc_offset[0] = (float)acc_sum[0] / samples;
    acc_offset[1] = (float)acc_sum[1] / samples;
    acc_offset[2] = (float)acc_sum[2] / samples;
    
    gyro_offset[0] = (float)gyro_sum[0] / samples;
    gyro_offset[1] = (float)gyro_sum[1] / samples;
    gyro_offset[2] = (float)gyro_sum[2] / samples;
}

/* ============================================================================
 * 数据读取
 * ============================================================================ */

/**
 * 读取加速度计
 *
 * @param ax, ay, az: 输出加速度 (g)
 */
void mpu6050_read_acc(float *ax, float *ay, float *az)
{
    uint8_t data[6];
    int16_t raw[3];
    
    mpu6050_read_regs(0x3B, data, 6);
    
    raw[0] = (int16_t)(data[0] << 8 | data[1]);  // X
    raw[1] = (int16_t)(data[2] << 8 | data[3]);  // Y
    raw[2] = (int16_t)(data[4] << 8 | data[5]);  // Z
    
    // 转换为g (±2g量程, 16384 LSB/g)
    *ax = (raw[0] - acc_offset[0]) / 16384.0f;
    *ay = (raw[1] - acc_offset[1]) / 16384.0f;
    *az = (raw[2] - acc_offset[2]) / 16384.0f;
}

/**
 * 读取陀螺仪
 *
 * @param gx, gy, gz: 输出角速度 (rad/s)
 */
void mpu6050_read_gyro(float *gx, float *gy, float *gz)
{
    uint8_t data[6];
    int16_t raw[3];
    
    mpu6050_read_regs(0x43, data, 6);
    
    raw[0] = (int16_t)(data[0] << 8 | data[1]);  // X
    raw[1] = (int16_t)(data[2] << 8 | data[3]);  // Y
    raw[2] = (int16_t)(data[4] << 8 | data[5]);  // Z
    
    // 转换为rad/s (±250°/s量程, 131 LSB/(°/s))
    *gx = (raw[0] - gyro_offset[0]) / 131.0f * 0.01745f;
    *gy = (raw[1] - gyro_offset[1]) / 131.0f * 0.01745f;
    *gz = (raw[2] - gyro_offset[2]) / 131.0f * 0.01745f;
}

/**
 * 读取全部数据
 */
void mpu6050_read_all(float *ax, float *ay, float *az,
                      float *gx, float *gy, float *gz)
{
    uint8_t data[14];
    
    mpu6050_read_regs(0x3B, data, 14);
    
    // 加速度
    int16_t ax_raw = (int16_t)(data[0] << 8 | data[1]);
    int16_t ay_raw = (int16_t)(data[2] << 8 | data[3]);
    int16_t az_raw = (int16_t)(data[4] << 8 | data[5]);
    
    *ax = (ax_raw - acc_offset[0]) / 16384.0f;
    *ay = (ay_raw - acc_offset[1]) / 16384.0f;
    *az = (az_raw - acc_offset[2]) / 16384.0f;
    
    // 陀螺仪
    int16_t gx_raw = (int16_t)(data[8] << 8 | data[9]);
    int16_t gy_raw = (int16_t)(data[10] << 8 | data[11]);
    int16_t gz_raw = (int16_t)(data[12] << 8 | data[13]);
    
    *gx = (gx_raw - gyro_offset[0]) / 131.0f * 0.01745f;
    *gy = (gy_raw - gyro_offset[1]) / 131.0f * 0.01745f;
    *gz = (gz_raw - gyro_offset[2]) / 131.0f * 0.01745f;
}

/* ============================================================================
 * 姿态计算 (互补滤波器)
 * ============================================================================ */

static float acc_angle[2] = {0, 0};  // 加速度计计算的倾角
static float gyro_angle[2] = {0, 0}; // 陀螺仪积分的角度
static float fused_angle[2] = {0, 0}; // 融合后的角度

// 互补滤波器系数
#define COMPLEMENTARY_ALPHA 0.98f

/**
 * 更新姿态角
 */
void mpu6050_update_attitude(void)
{
    float ax, ay, az;
    float gx, gy, gz;
    float dt = 0.01f;  // 100Hz
    
    // 读取数据
    mpu6050_read_all(&ax, &ay, &az, &gx, &gy, &gz);
    
    // 1. 加速度计计算倾角 (假设静止)
    acc_angle[0] = atan2(ay, az) * 57.2958f;  // Roll
    acc_angle[1] = atan2(-ax, sqrt(ay*ay + az*az)) * 57.2958f;  // Pitch
    
    // 2. 陀螺仪积分
    gyro_angle[0] += gx * dt;
    gyro_angle[1] += gy * dt;
    
    // 3. 互补滤波融合
    fused_angle[0] = COMPLEMENTARY_ALPHA * gyro_angle[0] + 
                     (1.0f - COMPLEMENTARY_ALPHA) * acc_angle[0];
    fused_angle[1] = COMPLEMENTARY_ALPHA * gyro_angle[1] + 
                     (1.0f - COMPLEMENTARY_ALPHA) * acc_angle[1];
    
    // 更新全局变量
    attitude[0] = fused_angle[0] * 0.01745f;  // Roll (rad)
    attitude[1] = fused_angle[1] * 0.01745f;  // Pitch (rad)
    attitude[2] = fused_angle[0];  // 也作为fall_risk输入
}

/* ============================================================================
 * Fall Risk 计算 (核心功能!)
 * ============================================================================ */

/**
 * 计算 fall_risk (摔倒风险)
 *
 * @return: 0.0 (安全) ~ 1.0 (极度危险)
 *
 * 逻辑:
 * - 正常站立: acc_magnitude ≈ 1.0g, 角度 ≈ 0
 * - 摔倒过程中: acc_magnitude 变化, 角度增大
 */
float mpu6050_get_fall_risk(void)
{
    float ax, ay, az;
    float gx, gy, gz;
    
    mpu6050_read_all(&ax, &ay, &az, &gx, &gy, &gz);
    
    // 1. 加速度幅值
    float magnitude = sqrt(ax*ax + ay*ay + az*az);
    
    // 平滑处理
    acc_magnitude = 0.9f * acc_magnitude + 0.1f * magnitude;
    
    // 2. 角度偏离 (Roll/Pitch)
    float angle_dev = fabs(attitude[0]) + fabs(attitude[1]);  // rad
    
    // 3. 综合 fall_risk
    float risk = 0.0f;
    
    // 加速度异常 (快速移动或碰撞)
    if (acc_magnitude > 1.3f) {
        risk += (acc_magnitude - 1.0f) * 0.5f;
    }
    
    // 角度过大
    if (angle_dev > 0.5f) {  // >30度
        risk += angle_dev * 0.3f;
    }
    
    // 陀螺仪角速度 (快速旋转)
    float gyro_mag = sqrt(gx*gx + gy*gy);
    if (gyro_mag > 2.0f) {  // >2 rad/s
        risk += (gyro_mag - 2.0f) * 0.2f;
    }
    
    // 钳制到 0~1
    if (risk > 1.0f) risk = 1.0f;
    if (risk < 0.0f) risk = 0.0f;
    
    fall_risk = risk;
    return fall_risk;
}

/* ============================================================================
 * 便捷接口
 * ============================================================================ */

/**
 * 获取姿态角 (弧度)
 */
void mpu6050_get_attitude(float *roll, float *pitch)
{
    *roll = attitude[0];
    *pitch = attitude[1];
}

/**
 * 获取 fall_risk
 */
float mpu6050_get_fall_risk_fast(void)
{
    return fall_risk;
}

/**
 * 打印状态 (调试)
 */
void mpu6050_print_status(void)
{
    float ax, ay, az, gx, gy, gz;
    mpu6050_read_all(&ax, &ay, &az, &gx, &gy, &gz);
    
    printf("[MPU6050] Acc: %.2f %.2f %.2f g | Gyro: %.2f %.2f %.2f rad/s | FallRisk: %.2f\n",
           ax, ay, az, gx, gy, gz, fall_risk);
}

/* ============================================================================
 * 完整使用示例
 * ============================================================================ */

/*
 * // main.c
 *
 * int main(void)
 * {
 *     HAL_Init();
 *     SystemClock_Config();
 *     MX_I2C1_Init();
 *     
 *     // 初始化MPU6050
 *     while (mpu6050_init()) {
 *         printf("MPU6050 init failed!\n");
 *         HAL_Delay(1000);
 *     }
 *     printf("MPU6050 initialized!\n");
 *     
 *     // 校准 (可选)
 *     mpu6050_calibrate(200);
 *     
 *     // 主循环
 *     while (1) {
 *         // 1. 更新姿态
 *         mpu6050_update_attitude();
 *         
 *         // 2. 获取 fall_risk
 *         float risk = mpu6050_get_fall_risk();
 *         
 *         // 3. 构造 v5 状态
 *         neural_state_t state = {
 *             .sensor_variance = risk,      // 运动剧烈程度
 *             .fall_risk_trend = risk,      // 摔倒风险
 *             .consensus_offset = 0.0f,     // 待定
 *             .balance_margin = 1.0f - risk,// 平衡余量
 *             .obstacle_proximity = 0.0f,   // 超声波读取
 *         };
 *         
 *         // 4. v5 推理
 *         neural_v5_fpu_infer_cmsis(&state, &control);
 *         
 *         HAL_Delay(10);  // 100Hz
 *     }
 * }
 */
