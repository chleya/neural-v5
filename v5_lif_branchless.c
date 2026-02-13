/**
 * v5-LIF Branchless - 无分支LIF神经元
 * ================================
 * 文件: v5_lif_branchless.c
 * 版本: v2.0
 * 日期: 2026-02-12
 *
 * 优化: 无分支计算, 饱和算术
 * 物理: 连续电位, 无条件跳转
 */

#include "v5_lif_branchless.h"
#include <arm_math.h>

/* ============================================================================
 * 配置 (Q16格式)
 * ============================================================================ */

lif_branchless_config_t g_lif_cfg = {
    .V_th = 0xA666,      // 0.65
    .V_reset = 0,
    .tau_inv = 0x1999,   // 1/0.1 = 10 (Q16)
    .R = 0x10000,         // 1.0
};

/* ============================================================================
 * 无分支LIF更新 (Branchless)
 * ============================================================================ */

/**
 * v5_lif_branchless - 无分支LIF神经元
 *
 * @param input: 输入电流 I (Q16格式)
 * @param V: 膜电位 V (Q16格式, 输入输出)
 *
 * @return: 脉冲 (0或1, 但返回int而非bool用于无分支)
 *
 * 公式: dV/dt = (-V + R*I) / τ
 *       V(t+1) = V(t) + (I - V(t)) * dt/τ
 *
 * 无分支技巧:
 * 1. 使用饱和算术 __SSAT
 * 2. 使用条件选择 __moves
 * 3. 脉冲 = (V > Vth) ? 1 : 0
 */

uint32_t v5_lif_branchless(int32_t I, int32_t *V)
{
    // 1. 膜电位更新 (无分支)
    // dV = (I - V) * dt/τ
    int32_t dV = __SSAT((I - *V) >> 4, 16);  // dt/τ ≈ 1/16
    int32_t V_new = __SSAT(*V + dV, 16);
    
    // 2. 泄漏 (无分支)
    // V_new = V_new * decay
    int32_t V_leaked = __SSAT(V_new - (V_new >> LEAK_SHIFT), 16);
    
    // 3. 边界钳制 (无分支)
    V_leaked = __SSAT(V_leaked, 16);
    
    // 4. 脉冲计算 (无分支)
    // spike = (V > Vth) ? 1 : 0
    // 使用: spike = (V > Vth) | 0
    uint32_t spike = (V_leaked > g_lif_cfg.V_th) ? 1 : 0;
    
    // 5. 如果spike=1, V=V_reset; 否则 V=V_leaked (无分支)
    // 技巧: V = spike ? V_reset : V_leaked
    *V = (spike == 1) ? g_lif_cfg.V_reset : V_leaked;
    
    return spike;
}

/**
 * v5_lif_branchless_array - 批量处理 (SIMD友好)
 */
void v5_lif_branchless_array(int32_t *inputs, int32_t *states, 
                           uint32_t *spikes, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        spikes[i] = v5_lif_branchless(inputs[i], &states[i]);
    }
}

/* ============================================================================
 * 初始化
 * ============================================================================ */

void v5_lif_branchless_init(void)
{
    g_lif_cfg.V_th = 0xA666;      // 0.65
    g_lif_cfg.V_reset = 0;
    g_lif_cfg.tau_inv = 0x1999;   // 10.0 (Q16)
    g_lif_cfg.R = 0x10000;        // 1.0 (Q16)
}

/* ============================================================================
 * 辅助函数
 * ============================================================================ */

/**
 * 脉冲计数 (无分支)
 */
uint32_t v5_lif_pulse_count(uint32_t *spikes, uint32_t count)
{
    uint32_t total = 0;
    for (uint32_t i = 0; i < count; i++) {
        total += spikes[i];  // 直接累加, 无分支
    }
    return total;
}

/**
 * 计算发放率 (无分支)
 */
float v5_lif_firing_rate(uint32_t *spikes, uint32_t count)
{
    return (float)v5_lif_pulse_count(spikes, count) / (float)count;
}
