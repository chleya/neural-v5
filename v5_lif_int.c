/**
 * v5-P6 LIF Neuron - 整数优化版本
 * 文件: neural_v5/v5_lif_int.c
 */

#include "v5_lif_int.h"
#include <string.h>

/* ============================================================================
 * 查表 (256点)
 * ============================================================================ */

static const uint16_t SIN_LUT[256] = { /* 省略完整表 */ };

/* ============================================================================
 * 配置
 * ============================================================================ */

lif_config_t g_lif_config;

void v5_lif_init(void)
{
    g_lif_config.V_th = 0xA666;     // Q16: 0.65
    g_lif_config.V_reset = 0;
    g_lif_config.tau = 0x1999;      // Q16: 0.1
    g_lif_config.R = 0x10000;       // Q16: 1.0
}

/**
 * v5_lif_update_int - LIF神经元更新 (整数运算)
 *
 * @param input: 输入 (0~4095)
 * @param state: 膜电位状态 (Q16格式)
 * @return: 脉冲 (0/1)
 */
uint8_t v5_lif_update_int(uint16_t input, int32_t *state)
{
    int32_t V = *state;
    
    // 输入 → Q16
    int32_t I = input << 4;
    
    // dV = (-V + R*I) / τ ≈ V * decay + I * (1-decay)
    // 使用近似: decay = 0.95 (0xF333)
    int32_t decay = 0xF333;
    int32_t V_new = q16_mul(V, decay) + q16_mul(I, 0xCCC);
    
    V_new = q16_saturate(V_new);
    *state = V_new;
    
    // 发放检测
    if (V_new > g_lif_config.V_th) {
        *state = g_lif_config.V_reset;
        return 1;
    }
    return 0;
}

/* 辅助函数 */
static inline int32_t q16_mul(int32_t a, int32_t b) {
    return (int32_t)((int64_t)a * b >> 16);
}
static inline int32_t q16_saturate(int32_t x) {
    if (x < 0) return 0;
    if (x > 0xFFFF) return 0xFFFF;
    return x;
}
