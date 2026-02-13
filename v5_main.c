/**
 * v5_main.c - Neural-v5 完整集成主循环
 * 
 * 文件: v5_main.c
 * 版本: v1.0
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * v5 Digital Swarm - 最终生命形态
 * 
 * 完整闭环:
 *  1. 本能采样 (Reflex) - v5_posture_core
 *  2. 神经调节 (Adapter) - neural_v5 (B1+B2)
 *  3. 应用控制 (Injection) - v5_evo_sync
 *  4. 执行与进化 (Evolution) - v5_actuator + neural_v5_update (B3)
 * ============================================================================
 */

#include "v5_main.h"
#include "v5_posture_core.h"
#include "v5_evo_sync.h"
#include "v5_actuator_interface.h"
#include "neural_v5.h"
#include "neural_v5_feature.h"
#include "neural_v5_core.h"
#include "neural_v5_update.h"

/* ============================================================================
 * 全局状态
 * ============================================================================ */

// 神经状态和控制
static neural_state_t g_current_state;
static neural_control_t g_control_output;

// 性能统计
static uint32_t g_loop_count = 0;
static float g_avg_cycle_time_us = 0.0f;
static uint32_t g_last_timestamp = 0;

/* ============================================================================
 * 主循环
 * ============================================================================ */

/**
 * v5_main_loop - 完整生命循环
 * 
 * 执行周期: 1ms (1000Hz)
 * 
 * 流程:
 *  1. 本能采样 (Reflex) - 传感器融合
 *  2. 神经调节 (Adapter) - 状态提取 + 推理
 *  3. 参数注入 (Injection) - 更新Evo-Sync参数
 *  4. 执行与进化 (Evolution) -  actuators + 学习
 */
void v5_main_loop(void)
{
    uint32_t start_time = v5_hal_get_tick();
    
    g_loop_count++;
    
    // ========== 1. 本能采样 (Reflex) ==========
    // 传感器读取和姿态融合
    v5_posture_core_tick();
    
    // ========== 2. 神经调节 (Adapter) ==========
    // B1: 特征提取
    neural_v5_get_state(&g_current_state);
    
    // B2: 推理映射
    neural_v5_infer(&g_current_state, &g_control_output);
    
    // ========== 3. 参数注入 (Injection) ==========
    // 将神经输出应用到L0层
    v5_evo_sync_set_params(g_control_output.lr_multiplier, 
                           g_control_output.entropy_rate);
    
    // ========== 4. 执行与进化 (Evolution) ==========
    // 执行控制输出
    v5_actuator_tick();
    
    // B3: 进化更新 (每5轮执行一次)
    if (g_loop_count % 5 == 0) {
        float reward = neural_v5_calculate_reward();
        neural_v5_update(reward);
    }
    
    // 性能监控
    uint32_t end_time = v5_hal_get_tick();
    uint32_t cycle_time = end_time - start_time;
    g_avg_cycle_time_us = (g_avg_cycle_time_us * 0.99f) + (cycle_time * 0.01f);
    
    // 心跳输出 (每秒)
    if (g_loop_count % 1000 == 0) {
        v5_debug_heartbeat();
    }
}

/* ============================================================================
 * 初始化
 * ============================================================================ */

/**
 * v5_system_init - 系统初始化
 */
void v5_system_init(void)
{
    // 硬件初始化
    v5_hal_init();
    
    // L0层初始化
    v5_posture_core_init();
    v5_evo_sync_init();
    v5_actuator_init();
    
    // L1层初始化 (Neural-v5)
    neural_v5_init();           // B1+B2
    neural_v5_init_weights();   // 设置本能权重
    neural_v5_reset_update();   // 重置进化状态
    
    g_loop_count = 0;
    g_last_timestamp = v5_hal_get_tick();
    
    // 启动心跳
    v5_debug_print("\n");
    v5_debug_print("╔════════════════════════════════════════════════════════════╗\n");
    v5_debug_print("║           Neural-v5 System Initialized                     ║\n");
    v5_debug_print("║           15KB培养皿中的数字生命体                         ║\n");
    v5_debug_print("╚════════════════════════════════════════════════════════════╝\n");
}

/* ============================================================================
 * 调试输出
 * ============================================================================ */

/**
 * v5_debug_heartbeat - 心跳输出
 */
void v5_debug_heartbeat(void)
{
    v5_debug_print("[v5] Cycle=%u, Time=%.2fus, LR=%.3f, Ent=%.3f\n",
                   g_loop_count,
                   g_avg_cycle_time_us,
                   g_control_output.lr_multiplier,
                   g_control_output.entropy_rate);
}

/**
 * v5_debug_print_status - 完整状态输出
 */
void v5_debug_print_status(void)
{
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║              Neural-v5 System Status                       ║\n");
    printf("╠════════════════════════════════════════════════════════════╣\n");
    printf("║  Loop Count:       %-10u                            ║\n", g_loop_count);
    printf("║  Avg Cycle Time:   %-10.2fus                        ║\n", g_avg_cycle_time_us);
    printf("╠════════════════════════════════════════════════════════════╣\n");
    printf("║  Control Output:                                          ║\n");
    printf("║    lr_multiplier:  %-10.3f                           ║\n", g_control_output.lr_multiplier);
    printf("║    entropy_rate:   %-10.3f                           ║\n", g_control_output.entropy_rate);
    printf("╠════════════════════════════════════════════════════════════╣\n");
    printf("║  Input State:                                            ║\n");
    printf("║    sensor_variance:  %-10.4f                          ║\n", g_current_state.sensor_variance);
    printf("║    fall_risk_trend:  %-10.4f                          ║\n", g_current_state.fall_risk_trend);
    printf("║    consensus_offset: %-10.4f                          ║\n", g_current_state.consensus_offset);
    printf("║    balance_margin:   %-10.4f                          ║\n", g_current_state.balance_margin);
    printf("╚════════════════════════════════════════════════════════════╝\n");
}

/**
 * v5_debug_print_weights - 打印当前权重
 */
void v5_debug_print_weights(void)
{
    neural_v5_print_weights();
    neural_v5_print_debug();
}
