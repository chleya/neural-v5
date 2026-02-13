/**
 * v5-EKF Minimal 头文件
 */

#ifndef V5_EKF_MINIMAL_H
#define V5_EKF_MINIMAL_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 类型定义
 * ============================================================================ */

typedef struct {
    float pitch;          // 俯仰角 (deg)
    float roll;          // 横滚角 (deg)
    float gyro_bias_pitch;
    float gyro_bias_roll;
    uint8_t initialized;
} ekf_state_t;

/* ============================================================================
 * 函数声明
 * ============================================================================ */

/**
 * 初始化EKF
 */
void v5_ekf_init(float ax, float ay, float az);

/**
 * 预测步 (角速度积分)
 */
void v5_ekf_predict(float gx, float gy, float gz, float dt);

/**
 * 更新步 (加速度修正)
 * @return: 创新值
 */
float v5_ekf_update(float ax, float ay, float az);

/**
 * 完整EKF一步
 * @return: 创新值 (用于λ计算)
 */
float v5_ekf_step(float ax, float ay, float az,
                  float gx, float gy, float gz, float dt);

/**
 * 获取姿态角
 */
void v5_ekf_get_pitch_roll(float *pitch, float *roll);

/**
 * 从创新计算λ
 */
float v5_ekf_calculate_lambda(float innovation);

/**
 * 互补滤波 (极简版)
 */
void v5_complementary_filter(float ax, float ay, float az,
                            float gx, float gy, float gz,
                            float dt, float alpha);

/**
 * 初始化 (最小化)
 */
void v5_ekf_minimal_init(void);

#ifdef __cplusplus
}
#endif

#endif // V5_EKF_MINIMAL_H
