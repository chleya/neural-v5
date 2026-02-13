/**
 * v5-Control Output 头文件
 */

#ifndef V5_CONTROL_OUTPUT_H
#define V5_CONTROL_OUTPUT_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量
 * ============================================================================ */

#define PWM_MAX        2000
#define PWM_MIN       -2000
#define PWM_DEADZONE   50

/* ============================================================================
 * 函数声明
 * ============================================================================ */

/**
 * 初始化控制输出
 */
void v5_control_output_init(void);

/**
 * 计算控制输出
 *
 * @param consensus: 共识值数组
 * @param vec_x: LLM速度指令 (-1.0 ~ 1.0)
 * @param vec_y: LLM转向指令 (-1.0 ~ 1.0)
 * @param pwm_left: 左轮PWM
 * @param pwm_right: 右轮PWM
 */
void v5_control_output_compute(float *consensus,
                               float vec_x,
                               float vec_y,
                               int16_t *pwm_left,
                               int16_t *pwm_right);

/**
 * 简化控制输出
 */
void v5_control_output_simple(float speed,
                              float turn,
                              int16_t *pwm_left,
                              int16_t *pwm_right);

/**
 * 紧急停止
 */
void v5_control_output_stop(int16_t *pwm_left,
                            int16_t *pwm_right);

/**
 * 获取当前PWM
 */
void v5_control_output_get_pwm(int16_t *left,
                               int16_t *right);

/**
 * 设置增益
 */
void v5_control_output_set_gains(float base_speed,
                                 float velocity_gain,
                                 float turn_gain);

/**
 * 获取统计
 */
void v5_control_output_get_stats(uint32_t *count,
                                 int16_t *last_left,
                                 int16_t *last_right);

/**
 * 打印状态
 */
void v5_control_output_print_status(void);

/**
 * 正运动学
 */
void v5_ik_forward(float *joint_angles, float *position);

/**
 * 逆运动学
 */
void v5_ik_inverse(float *velocity, float *joint_speeds);

/**
 * PWM限幅
 */
int16_t v5_limit_pwm(int16_t pwm);

/**
 * 死区补偿
 */
float v5_deadzone_compensate(float input, float threshold);

#ifdef __cplusplus
}
#endif

#endif // V5_CONTROL_OUTPUT_H
