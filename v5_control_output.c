/**
 * v5-Control Output - 控制输出模块
 * ==================================
 * 文件: v5_control_output.c
 * 版本: v1.0
 * 日期: 2026-02-12
 *
 * 功能: 将共识值转换为电机PWM
 * 核心理念: 微分驱动 + 线性叠加
 */

#include "v5_control_output.h"
#include <math.h>

/* ============================================================================
 * 配置
 * ============================================================================ */

#define PWM_MAX            2000    // 最大PWM
#define PWM_MIN            -2000   // 最小PWM
#define PWM_DEADZONE      50      // 死区

/* 微分驱动参数 */
#define BASE_SPEED         500     // 基础速度
#define VELOCITY_SCALE    1500    // 速度缩放
#define TURN_SCALE         800     // 转向缩放

/* ============================================================================
 * 状态
 * ============================================================================ */

static struct {
    int16_t pwm_left;
    int16_t pwm_right;
    float base_speed;
    float velocity_gain;
    float turn_gain;
    uint32_t output_count;
} g_control;

/* ============================================================================
 * 核心函数
 * ============================================================================ */

/**
 * v5_control_output_init - 初始化控制输出
 */
void v5_control_output_init(void)
{
    g_control.pwm_left = 0;
    g_control.pwm_right = 0;
    g_control.base_speed = BASE_SPEED;
    g_control.velocity_gain = VELOCITY_SCALE;
    g_control.turn_gain = TURN_SCALE;
    g_control.output_count = 0;
}

/**
 * v5_control_output_compute - 计算控制输出
 *
 * 将共识状态与LLM指令线性组合，生成PWM
 *
 * @param consensus: 共识值数组 [left, right, center, ...]
 * @param vec_x: LLM速度指令 (-1.0 ~ 1.0)
 * @param vec_y: LLM转向指令 (-1.0 ~ 1.0)
 * @param pwm_left: 左轮PWM输出
 * @param pwm_right: 右轮PWM输出
 */
void v5_control_output_compute(float *consensus,
                               float vec_x,
                               float vec_y,
                               int16_t *pwm_left,
                               int16_t *pwm_right)
{
    /* =============================================================
     * 1. 从共识值提取基础步态
     * ============================================================= */
    
    // 共识值的含义:
    // consensus[0] = 左关节目标
    // consensus[1] = 右关节目标
    // consensus[2] = 脊柱/中心目标
    
    float left_target = (NODE_COUNT > 0) ? consensus[0] : 0;
    float right_target = (NODE_COUNT > 1) ? consensus[1] : 0;
    
    /* =============================================================
     * 2. 计算基础速度 (从共识)
     * ============================================================= */
    
    float base_v = g_control.base_speed;
    
    // 如果共识值有变化趋势，使用它调整基础速度
    if (NODE_COUNT >= 2) {
        float trend = (left_target + right_target) / 2.0f;
        base_v *= (1.0f + trend);  // 缩放
    }
    
    /* =============================================================
     * 3. 叠加LLM速度指令
     * ============================================================= */
    
    float velocity = base_v * vec_x;  // vec_x控制速度
    
    /* =============================================================
     * 4. 叠加LLM转向指令 (微分驱动)
     * ============================================================= */
    
    // 转向时: 左轮减速, 右轮加速
    float turn = g_control.turn_gain * vec_y;
    float left_final = velocity - turn;
    float right_final = velocity + turn;
    
    /* =============================================================
     * 5. 应用共识微调
     * ============================================================= */
    
    if (NODE_COUNT >= 2) {
        left_final += left_target * g_control.velocity_gain * 0.1f;
        right_final += right_target * g_control.velocity_gain * 0.1f;
    }
    
    /* =============================================================
     * 6. 饱和限幅 (__SSAT等效)
     * ============================================================= */
    
    left_final = fmaxf(PWM_MIN, fminf(PWM_MAX, left_final));
    right_final = fmaxf(PWM_MIN, fminf(PWM_MAX, right_final));
    
    /* =============================================================
     * 7. 死区处理
     * ============================================================= */
    
    int16_t left_int = (int16_t)left_final;
    int16_t right_int = (int16_t)right_final;
    
    if (fabsf(left_final) < PWM_DEADZONE) {
        left_int = 0;
    }
    if (fabsf(right_final) < PWM_DEADZONE) {
        right_int = 0;
    }
    
    /* =============================================================
     * 8. 输出
     * ============================================================= */
    
    *pwm_left = left_int;
    *pwm_right = right_int;
    
    g_control.pwm_left = left_int;
    g_control.pwm_right = right_int;
    g_control.output_count++;
}

/**
 * v5_control_output_simple - 简化控制输出
 *
 * @param speed: 速度 (-1.0 ~ 1.0)
 * @param turn: 转向 (-1.0 ~ 1.0)
 */
void v5_control_output_simple(float speed,
                              float turn,
                              int16_t *pwm_left,
                              int16_t *pwm_right)
{
    float v = g_control.base_speed * speed;
    float t = g_control.turn_gain * turn;
    
    float left = v - t;
    float right = v + t;
    
    /* 饱和 */
    left = fmaxf(PWM_MIN, fminf(PWM_MAX, left));
    right = fmaxf(PWM_MIN, fminf(PWM_MAX, right));
    
    *pwm_left = (int16_t)left;
    *pwm_right = (int16_t)right;
}

/**
 * v5_control_output_stop - 紧急停止
 */
void v5_control_output_stop(int16_t *pwm_left, int16_t *pwm_right)
{
    *pwm_left = 0;
    *pwm_right = 0;
    g_control.pwm_left = 0;
    g_control.pwm_right = 0;
}

/* ============================================================================
 * 辅助函数
 * ============================================================================ */

/**
 * v5_control_output_get_pwm - 获取当前PWM
 */
void v5_control_output_get_pwm(int16_t *left, int16_t *right)
{
    *left = g_control.pwm_left;
    *right = g_control.pwm_right;
}

/**
 * v5_control_output_set_gains - 设置增益
 */
void v5_control_output_set_gains(float base_speed,
                                  float velocity_gain,
                                  float turn_gain)
{
    g_control.base_speed = base_speed;
    g_control.velocity_gain = velocity_gain;
    g_control.turn_gain = turn_gain;
}

/**
 * v5_control_output_get_stats - 获取统计
 */
void v5_control_output_get_stats(uint32_t *count,
                                  int16_t *last_left,
                                  int16_t *last_right)
{
    *count = g_control.output_count;
    *last_left = g_control.pwm_left;
    *last_right = g_control.pwm_right;
}

/**
 * v5_control_output_print_status - 打印状态
 */
void v5_control_output_print_status(void)
{
    printf("\n[Control Output Status]");
    printf("\n  Outputs: %lu", g_control.output_count);
    printf("\n  Last PWM: L=%d, R=%d",
           g_control.pwm_left, g_control.pwm_right);
    printf("\n  Gains: base=%.0f, vel=%.0f, turn=%.0f",
           g_control.base_speed,
           g_control.velocity_gain,
           g_control.turn_gain);
}

/* ============================================================================
 * 运动学函数
 * ============================================================================ */

/**
 * v5_ik_forward - 正运动学
 *
 * @param joint_angles: 关节角度数组
 * @param position: 输出位置 [x, y, theta]
 */
void v5_ik_forward(float *joint_angles, float *position)
{
    /* 简化: 差分驱动正运动学 */
    float v_left = joint_angles[0];
    float v_right = joint_angles[1];
    
    // 线速度
    position[0] = (v_left + v_right) / 2.0f;  // x
    
    // 角速度
    position[2] = (v_right - v_left) / 2.0f;  // theta
}

/**
 * v5_ik_inverse - 逆运动学
 *
 * @param velocity: 目标速度 [v, omega]
 * @param joint_speeds: 关节速度输出
 */
void v5_ik_inverse(float *velocity, float *joint_speeds)
{
    float v = velocity[0];      // 线速度
    float omega = velocity[1];  // 角速度
    
    // 差分驱动逆运动学
    joint_speeds[0] = v - omega * 0.1f;  // 左轮
    joint_speeds[1] = v + omega * 0.1f;  // 右轮
}

/**
 * v5_limit_pwm - PWM限幅
 */
int16_t v5_limit_pwm(int16_t pwm)
{
    if (pwm > PWM_MAX) return PWM_MAX;
    if (pwm < PWM_MIN) return PWM_MIN;
    return pwm;
}

/**
 * v5_deadzone_compensate - 死区补偿
 */
float v5_deadzone_compensate(float input, float threshold)
{
    if (fabsf(input) < threshold) {
        return 0;
    }
    if (input > 0) {
        return input + threshold;
    } else {
        return input - threshold;
    }
}

/* ============================================================================
 * 使用示例
 * ============================================================================ */

/*
 * // 简单调用
 * int16_t pwm_l, pwm_r;
 *
 * // 前进
 * v5_control_output_simple(0.5, 0.0, &pwm_l, &pwm_r);
 * v5_pwm_set(pwm_l, pwm_r);
 *
 * // 原地左转
 * v5_control_output_simple(0.0, -0.5, &pwm_l, &pwm_r);
 * v5_pwm_set(pwm_l, pwm_r);
 *
 * // 弧线前进
 * v5_control_output_simple(0.8, 0.3, &pwm_l, &pwm_r);
 * v5_pwm_set(pwm_l, pwm_r);
 *
 * // 带共识的复杂调用
 * float consensus[4] = {0.1, 0.2, 0.0, 0.0};
 * v5_control_output_compute(consensus, 0.5, 0.1, &pwm_l, &pwm_r);
 * v5_pwm_set(pwm_l, pwm_r);
 *
 * // 紧急停止
 * v5_control_output_stop(&pwm_l, &pwm_r);
 * v5_pwm_set(0, 0);
 */

/*
 * // Python端参数生成
 *
 * class DifferentialDrive:
 *     def compute(self, v, omega):
 *         """
 *         v: 线速度 (-1.0 ~ 1.0)
 *         omega: 角速度 (-1.0 ~ 1.0)
 *         """
 *         wheel_base = 0.1  # 轮距
 *         wheel_radius = 0.03  # 轮半径
 *
 *         # 差分驱动
 *         v_left = (v - omega * wheel_base / 2) / wheel_radius
 *         v_right = (v + omega * wheel_base / 2) / wheel_radius
 *
 *         # 映射到PWM
 *         pwm_left = int(v_left * 2000)
 *         pwm_right = int(v_right * 2000)
 *
 *         return pwm_left, pwm_right
 */
