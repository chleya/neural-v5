/**
 * v5-P6 LIF Neuron - 整数优化版本 头文件
 */

#ifndef V5_LIF_INT_H
#define V5_LIF_INT_H

#include <stdint.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 类型定义
 * ============================================================================ */

typedef struct {
    int32_t V_th;      // Q16格式阈值
    int32_t V_reset;   // Q16格式复位值
    int32_t tau;       // Q16格式时间常数
    int32_t R;         // Q16格式电阻
} lif_config_t;

/* ============================================================================
 * 外部函数
 * ============================================================================ */

extern lif_config_t g_lif_config;

/**
 * 初始化LIF
 */
void v5_lif_init(void);

/**
 * LIF更新 (整数运算)
 *
 * @param input: 输入 (0~4095)
 * @param state: 膜电位状态 (Q16格式)
 * @return: 脉冲 (0/1)
 */
uint8_t v5_lif_update_int(uint16_t input, int32_t *state);

/**
 * LIF更新 (浮点版, 用于对比)
 */
float v5_lif_update_float(float input, float *state);

#ifdef __cplusplus
}
#endif

#endif // V5_LIF_INT_H
