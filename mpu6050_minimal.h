/**
 * MPU6050 极简I2C驱动头文件
 *
 * 文件: mpu6050_minimal.h
 * 版本: v1.0
 * 日期: 2026-02-11
 */

#ifndef MPU6050_MINIMAL_H
#define MPU6050_MINIMAL_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 外部函数声明
 * ============================================================================ */

/**
 * MPU6050初始化
 *
 * @return: 0=成功, 1=失败
 */
uint8_t mpu6050_init(void);

/**
 * 校准 (静止时调用)
 *
 * @note: 保持传感器静止至少2秒
 */
void mpu6050_calibrate(uint16_t samples);

/**
 * 读取加速度计
 *
 * @param ax, ay, az: 输出加速度 (g)
 */
void mpu6050_read_acc(float *ax, float *ay, float *az);

/**
 * 读取陀螺仪
 *
 * @param gx, gy, gz: 输出角速度 (rad/s)
 */
void mpu6050_read_gyro(float *gx, float *gy, float *gz);

/**
 * 读取全部数据
 */
void mpu6050_read_all(float *ax, float *ay, float *az,
                      float *gx, float *gy, float *gz);

/**
 * 更新姿态角 (互补滤波)
 */
void mpu6050_update_attitude(void);

/**
 * 计算 fall_risk (摔倒风险)
 *
 * @return: 0.0 (安全) ~ 1.0 (极度危险)
 */
float mpu6050_get_fall_risk(void);

/**
 * 获取姿态角 (弧度)
 */
void mpu6050_get_attitude(float *roll, float *pitch);

/**
 * 获取 fall_risk (快速, 使用缓存值)
 */
float mpu6050_get_fall_risk_fast(void);

/**
 * 打印状态 (调试)
 */
void mpu6050_print_status(void);

#ifdef __cplusplus
}
#endif

#endif // MPU6050_MINIMAL_H
