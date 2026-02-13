/**
 * v5-P6 Instinct Layer - 本能层 (硬实时保护)
 * 文件: neural_v5/v5_instinct.c
 *
 * 功能: 平衡保持、跌倒保护
 * 时限: <10ms 强制响应
 */

#include "v5_instinct.h"
#include "v5_lif_int.h"
#include <math.h>
#include <string.h>

/* ============================================================================
 * 配置
 * ============================================================================ */

#define BALANCE_THRESHOLD     0.3f    // 30度倾角阈值
#define FALL_THRESHOLD       0.6f    // 60度危险阈值
#define PWM_EMERGENCY        2000    // 紧急PWM

static instinct_state_t g_instinct_state;

/* ============================================================================
 * 本能反应
 * ============================================================================ */

void v5_instinct_init(void)
{
    memset(&g_instinct_state, 0, sizeof(g_instinct_state));
}

void v5_instinct_tick(uint32_t now_ms)
{
    // 读取倾角
    float pitch, roll;
    mpu6050_get_attitude(&pitch, &roll);
    
    g_instinct_state.pitch = pitch;
    g_instinct_state.roll = roll;
    
    // 计算倾角幅值
    float tilt = sqrtf(pitch*pitch + roll*roll);
    
    // 1. 平衡保持 (轻微倾斜)
    if (tilt > BALANCE_THRESHOLD && tilt < FALL_THRESHOLD) {
        // 补偿方向: 向倾斜方向的反方向转动
        int16_t correction = (int16_t)(tilt * 500);
        
        if (pitch > 0) {
            // 向前倾斜 → 向后
            g_instinct_state.pwm_left = -correction;
            g_instinct_state.pwm_right = -correction;
        } else {
            // 向后倾斜 → 向前
            g_instinct_state.pwm_left = correction;
            g_instinct_state.pwm_right = correction;
        }
        
        g_instinct_state.mode = INSTINCT_BALANCE;
    }
    // 2. 跌倒保护 (严重倾斜)
    else if (tilt >= FALL_THRESHOLD) {
        // 紧急停止
        g_instinct_state.pwm_left = 0;
        g_instinct_state.pwm_right = 0;
        g_instinct_state.mode = INSTINCT_FALL_PROTECT;
        g_instinct_state.fall_detected = 1;
    }
    // 3. 正常
    else {
        g_instinct_state.pwm_left = 0;
        g_instinct_state.pwm_right = 0;
        g_instinct_state.mode = INSTINCT_NONE;
    }
    
    // 更新统计
    g_instinct_state.tick_count++;
}

void v5_instinct_emergency(void)
{
    // 紧急模式: 停止所有输出
    g_instinct_state.pwm_left = 0;
    g_instinct_state.pwm_right = 0;
    g_instinct_state.mode = INSTINCT_EMERGENCY;
    g_instinct_state.emergency_count++;
}

void v5_instinct_get_state(instinct_state_t *state)
{
    memcpy(state, &g_instinct_state, sizeof(g_instinct_state));
}
