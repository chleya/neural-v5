/**
 * v5-EKF Minimal - 精简6轴姿态融合
 * ===============================
 * 文件: v5_ekf_minimal.c
 * 版本: v1.0
 * 日期: 2026-02-12
 *
 * 极简设计:
 * - 预测: 角速度积分 (高频)
 * - 更新: 加速度修正 (低频)
 * - 输出: 姿态角 (pitch, roll)
 *
 * 数学:
 *   Pitch = atan2(ay, az)
 *   Roll  = atan2(-ax, sqrt(ay^2 + az^2))
 */

#include "v5_ekf_minimal.h"
#include <math.h>

/* ============================================================================
 * 配置
 * ============================================================================ */

#define PI              3.14159265358979f
#define RAD_TO_DEG      (180.0f / PI)
#define DEG_TO_RAD      (PI / 180.0f)

/* EKF状态: [pitch, roll, bias_pitch, bias_roll] */
#define STATE_DIM       4
#define MEAS_DIM        2

/* ============================================================================
 * 状态
 * ============================================================================ */

static ekf_state_t g_ekf;

/* 简化的协方差矩阵 (对角) */
static float g_P[STATE_DIM][STATE_DIM] = {
    {0.1f, 0, 0, 0},
    {0, 0.1f, 0, 0},
    {0, 0, 0.01f, 0},
    {0, 0, 0, 0.01f}
};

/* 过程噪声 ( tunable ) */
static const float Q = 0.001f;

/* 测量噪声 ( tunable ) */
static const float R = 0.1f;

/* ============================================================================
 * 核心EKF
 * ============================================================================ */

/**
 * v5_ekf_init - 初始化EKF
 */
void v5_ekf_init(float ax, float ay, float az)
{
    /* 初始姿态 (从加速度计算) */
    g_ekf.pitch = atan2f(ay, az);
    g_ekf.roll = atan2f(-ax, sqrtf(ay*ay + az*az));
    
    /* 陀螺仪偏置初始化为0 */
    g_ekf.gyro_bias_pitch = 0;
    g_ekf.gyro_bias_roll = 0;
    
    /* 重置协方差 */
    for (int i = 0; i < STATE_DIM; i++) {
        for (int j = 0; j < STATE_DIM; j++) {
            g_P[i][j] = (i == j) ? 0.1f : 0;
        }
    }
    
    g_ekf.initialized = 1;
}

/**
 * v5_ekf_predict - 预测步 (角速度积分)
 *
 * @param gx, gy, gz: 陀螺仪数据 (rad/s)
 * @param dt: 时间步 (秒)
 */
void v5_ekf_predict(float gx, float gy, float gz, float dt)
{
    if (!g_ekf.initialized) return;
    
    /* 去除偏置 */
    float gx_corr = gx - g_ekf.gyro_bias_pitch;
    float gz_corr = gz - g_ekf.gyro_bias_roll;
    
    /* 状态预测 (欧拉积分) */
    /* pitch_dot = gx + sin(pitch)*tan(roll)*gz */
    /* roll_dot  = cos(pitch)*gz */
    
    float cos_p = cosf(g_ekf.pitch);
    float sin_p = sinf(g_ekf.pitch);
    float tan_r = tanf(g_ekf.roll);
    
    float pitch_dot = gx_corr + sin_p * tan_r * gz_corr;
    float roll_dot = cos_p * gz_corr;
    
    g_ekf.pitch += pitch_dot * dt;
    g_ekf.roll += roll_dot * dt;
    
    /* 协方差预测: P = F*P*F' + Q */
    /* 简化: P[i][i] += Q */
    for (int i = 0; i < STATE_DIM; i++) {
        g_P[i][i] += Q;
    }
}

/**
 * v5_ekf_update - 更新步 (加速度修正)
 *
 * @param ax, ay, az: 加速度数据 (g)
 *
 * @return: 创新 (innovation) - 用于计算λ
 */
float v5_ekf_update(float ax, float ay, float az)
{
    if (!g_ekf.initialized) return 0;
    
    /* 测量预测 (重力矢量) */
    float z_pred_pitch = atan2f(ay, az);
    float z_pred_roll = atan2f(-ax, sqrtf(ay*ay + az*az));
    
    /* 测量残差 */
    float y_pitch = z_pred_pitch - g_ekf.pitch;
    float y_roll = z_pred_roll - g_ekf.roll;
    
    /* 创新协方差 */
    float S_pitch = g_P[0][0] + R;
    float S_roll = g_P[1][1] + R;
    
    /* 卡尔曼增益 */
    float K_pitch = g_P[0][0] / S_pitch;
    float K_roll = g_P[1][1] / S_roll;
    
    /* 状态更新 */
    g_ekf.pitch += K_pitch * y_pitch;
    g_ekf.roll += K_roll * y_roll;
    
    /* 偏置估计 */
    g_ekf.gyro_bias_pitch += K_pitch * y_pitch * 0.01f;
    g_ekf.gyro_bias_roll += K_roll * y_roll * 0.01f;
    
    /* 协方差更新 */
    g_P[0][0] *= (1 - K_pitch);
    g_P[1][1] *= (1 - K_roll);
    
    /* 返回创新幅值 (用于λ计算) */
    float innovation = sqrtf(y_pitch*y_pitch + y_roll*y_roll);
    return innovation;
}

/**
 * v5_ekf_step - 完整EKF一步
 *
 * @return: 创新值 (innovation) - 越大说明扰动越大
 */
float v5_ekf_step(float ax, float ay, float az, 
                 float gx, float gy, float gz, float dt)
{
    if (!g_ekf.initialized) {
        v5_ekf_init(ax, ay, az);
        return 0;
    }
    
    /* 预测 */
    v5_ekf_predict(gx, gy, gz, dt);
    
    /* 更新 */
    float innovation = v5_ekf_update(ax, ay, az);
    
    return innovation;
}

/**
 * v5_ekf_get_pitch_roll - 获取姿态角
 */
void v5_ekf_get_pitch_roll(float *pitch, float *roll)
{
    *pitch = g_ekf.pitch * RAD_TO_DEG;
    *roll = g_ekf.roll * RAD_TO_DEG;
}

/**
 * v5_ekf_calculate_lambda - 从EKF创新计算λ
 *
 * @return: 扰动度
 */
float v5_ekf_calculate_lambda(float innovation)
{
    /* 创新转换为λ */
    /* 典型值: 0.01 ~ 0.1 */
    return innovation;
}

/* ============================================================================
 * 简化的互补滤波器 (更低开销)
 * ============================================================================ */

/**
 * v5_complementary_filter - 互补滤波 (极简版)
 *
 * 优点: 无需矩阵运算
 * 缺点: 精度略低
 *
 * @param ax, ay, az: 加速度 (g)
 * @param gx, gy, gz: 陀螺仪 (rad/s)
 * @param alpha: 融合系数 (0.95 ~ 0.99)
 */
void v5_complementary_filter(float ax, float ay, float az,
                            float gx, float gy, float gz,
                            float dt, float alpha)
{
    static float pitch = 0, roll = 0;
    
    /* 加速度计算姿态 */
    float acc_pitch = atan2f(ay, az);
    float acc_roll = atan2f(-ax, sqrtf(ay*ay + az*az));
    
    /* 陀螺仪积分 */
    pitch += gx * dt;
    roll += gz * dt;
    
    /* 融合 */
    pitch = alpha * pitch + (1 - alpha) * acc_pitch;
    roll = alpha * roll + (1 - alpha) * acc_roll;
    
    g_ekf.pitch = pitch;
    g_ekf.roll = roll;
}

/* ============================================================================
 * 初始化
 * ============================================================================ */

void v5_ekf_minimal_init(void)
{
    g_ekf.initialized = 0;
}
