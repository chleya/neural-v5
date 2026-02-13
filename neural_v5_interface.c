/**
 * neural_v5_interface.c - 外部接口实现
 * 
 * 文件: neural_v5_interface.c
 * 版本: v1.0
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * 说明:
 *  此文件实现Neural-v5与v5_posture_core、v5_evo_sync的软件连接
 * ============================================================================
 */

#include "neural_v5_interface.h"
#include "neural_v5.h"
#include "v5_posture_core.h"
#include "v5_evo_sync.h"
#include <string.h>

/* ============================================================================
 * 模拟数据 (仅在TEST_MODE下使用)
 * ============================================================================ */

#ifdef NEURAL_V5_TEST_MODE

static float g_mock_imu_variance = 0.01f;
static float g_mock_consensus_div = 0.05f;
static float g_mock_fall_risk = 0.1f;
static float g_mock_balance_margin = 0.8f;
static float g_mock_convergence_score = 0.95f;

void neural_v5_set_mock_data(float variance, float risk, float consensus, float margin) {
    g_mock_imu_variance = variance;
    g_mock_fall_risk = risk;
    g_mock_consensus_div = consensus;
    g_mock_balance_margin = margin;
}

void neural_v5_set_mock_convergence(float score) {
    g_mock_convergence_score = score;
}

#endif

/* ============================================================================
 * v5_posture_core 接口实现 (真实连接)
 * ============================================================================ */

/**
 * v5_posture_get_imu_variance - 获取IMU融合方差
 * 
 * @return: 4个IMU的方差均值 (0~1)
 * @note: 连接到v5_posture_core获取真实数据
 */
float v5_posture_get_imu_variance(void)
{
#ifdef NEURAL_V5_TEST_MODE
    return g_mock_imu_variance;
#else
    // 从v5_posture_core获取平衡向量，计算IMU方差
    balance_vector_t bv = v5_posture_get_balance_vector();
    
    // 计算融合加速度的方差 (近似)
    float accel_var = (bv.fused_ax * bv.fused_ax + 
                      bv.fused_ay * bv.fused_ay + 
                      (bv.fused_az - 1.0f) * (bv.fused_az - 1.0f)) / 3.0f;
    
    // 计算角速度方差
    float gyro_var = (bv.angular_velocity_x * bv.angular_velocity_x + 
                     bv.angular_velocity_y * bv.angular_velocity_y) / 2.0f;
    
    // 综合方差 (归一化到0~1)
    float combined_var = accel_var * 0.7f + gyro_var * 0.3f;
    
    // Clamp到有效范围
    return combined_var > 1.0f ? 1.0f : combined_var;
#endif
}

/**
 * v5_posture_get_consensus_divergence - 获取共识分歧度
 * 
 * @return: 传感器间的信任分歧 (0~1)
 * @note: 连接到v5_posture_core获取真实共识状态
 */
float v5_posture_get_consensus_divergence(void)
{
#ifdef NEURAL_V5_TEST_MODE
    return g_mock_consensus_div;
#else
    // 从v5_posture_core获取共识状态
    consensus_state_t cs = v5_posture_get_consensus();
    
    // 分歧度 = 1 - 平均置信度
    float divergence = 1.0f - cs.avg_confidence;
    
    // Clamp到有效范围
    return divergence > 1.0f ? 1.0f : (divergence < 0.0f ? 0.0f : divergence);
#endif
}

/**
 * v5_posture_get_fall_risk - 获取摔倒风险
 * 
 * @return: 摔倒风险结构体
 */
fall_risk_t v5_posture_get_fall_risk(void)
{
#ifdef NEURAL_V5_TEST_MODE
    fall_risk_t fr = {
        .current_risk = g_mock_fall_risk,
        .trend = 0,
        .time_to_fall_ms = 0
    };
    return fr;
#else
    // 直接从v5_posture_core获取真实数据
    return v5_posture_get_fall_risk();
#endif
}

/**
 * v5_posture_get_balance_vector - 获取平衡向量
 * 
 * @return: 平衡向量结构体
 */
balance_vector_t v5_posture_get_balance_vector(void)
{
#ifdef NEURAL_V5_TEST_MODE
    balance_vector_t bv = {
        .fused_ax = 0.0f,
        .fused_ay = 0.0f,
        .fused_az = 1.0f,
        .angular_velocity_x = 0.0f,
        .angular_velocity_y = 0.0f,
        .tilt_x = 0.0f,
        .tilt_y = 0.0f,
        .zmp_x = 0.0f,
        .zmp_y = 0.0f,
        .zmp_status = 0,
        .balance_margin = g_mock_balance_margin
    };
    return bv;
#else
    // 直接从v5_posture_core获取真实数据
    return v5_posture_get_balance_vector();
#endif
}

/**
 * v5_posture_get_consensus - 获取共识状态
 * 
 * @return: 共识状态结构体
 */
consensus_state_t v5_posture_get_consensus(void)
{
#ifdef NEURAL_V5_TEST_MODE
    consensus_state_t cs = {
        .consensus_roll = 0.0f,
        .consensus_pitch = 0.0f,
        .target_roll = 0.0f,
        .target_pitch = 0.0f,
        .valid_sensors = 4,
        .total_confidence = 1.0f - g_mock_consensus_div,
        .trust_weight = 1.0f,
        .emergency_interventions = 0,
        .isolated_sensors = 0,
        .sample_count = 1000,
        .avg_confidence = 1.0f - g_mock_consensus_div
    };
    return cs;
#else
    // 直接从v5_posture_core获取真实数据
    return v5_posture_get_consensus();
#endif
}

/**
 * v5_posture_get_state - 获取完整姿态状态
 * 
 * @return: 姿态状态
 */
posture_state_t v5_posture_get_state(void)
{
#ifdef NEURAL_V5_TEST_MODE
    return POSTURE_STABLE;
#else
    return v5_posture_get_state();
#endif
}

/* ============================================================================
 * v5_evo_sync 接口实现 (真实连接)
 * ============================================================================ */

/**
 * v5_evo_sync_set_params - 设置Evo-Sync参数
 * 
 * @param lr_multiplier: 学习率乘数 (0.5~2.0)
 * @param entropy_rate: 熵增速度 (0.5~2.0)
 * @note: 将Neural-v5的输出传递给Evo-Sync
 */
void v5_evo_sync_set_params(float lr_multiplier, float entropy_rate)
{
#ifdef NEURAL_V5_TEST_MODE
    (void)lr_multiplier;
    (void)entropy_rate;
#else
    // TODO: 实现到v5_evo_sync的连接
    // 方案1: 通过Evo-Sync的set_pressure接口传递参数
    // 方案2: 设置全局变量供Evo-Sync读取
    // 方案3: 创建新的接口函数
    
    // 临时实现: 调用调试打印
    // v5_evo_sync_debug_print();
    
    // 注意: 需要根据v5_evo_sync的实际接口修改
    (void)lr_multiplier;
    (void)entropy_rate;
#endif
}

/**
 * v5_evo_sync_get_total_weight - 获取总权重
 * 
 * @return: 当前共识的总权重
 */
float v5_evo_sync_get_total_weight(void)
{
#ifdef NEURAL_V5_TEST_MODE
    return 1.0f;
#else
    // 从v5_evo_sync获取状态
    evo_sync_state_t state = v5_evo_sync_get_state();
    
    // 返回信任权重
    return state.trust_weight;
#endif
}

/**
 * v5_evo_sync_get_consensus_stability - 获取共识稳定性
 * 
 * @return: 共识稳定性 (0~1)
 */
float v5_evo_sync_get_consensus_stability(void)
{
#ifdef NEURAL_V5_TEST_MODE
    return g_mock_convergence_score;
#else
    // 从v5_evo_sync获取收敛分数
    float score = v5_evo_sync_get_convergence_score();
    
    return score;
#endif
}

/**
 * v5_evo_sync_get_convergence_score - 获取收敛分数
 * 
 * @return: 收敛分数 (0~1)
 */
float v5_evo_sync_get_convergence_score(void)
{
#ifdef NEURAL_V5_TEST_MODE
    return g_mock_convergence_score;
#else
    return v5_evo_sync_get_convergence_score();
#endif
}

/* ============================================================================
 * 硬件抽象层接口 (存根，需要根据平台实现)
 * ============================================================================ */

uint32_t v5_hal_get_tick_ms(void)
{
#ifdef NEURAL_V5_TEST_MODE
    return 0;
#else
    // STM32实现示例:
    // return HAL_GetTick();
    
    // 通用实现 (需要根据平台修改)
    return 0;
#endif
}

void v5_hal_delay_ms(uint32_t ms)
{
#ifdef NEURAL_V5_TEST_MODE
    (void)ms;
#else
    // STM32实现示例:
    // HAL_Delay(ms);
    
    // 通用实现 (需要根据平台修改)
    (void)ms;
#endif
}

/* ============================================================================
 * 测试辅助函数 (仅在TEST_MODE下有效)
 * ============================================================================ */

#ifdef NEURAL_V5_TEST_MODE

void neural_v5_interface_test_smooth_floor(void)
{
    neural_v5_set_mock_data(0.01f, 0.0f, 0.0f, 0.8f);
    neural_v5_set_mock_convergence(0.98f);
}

void neural_v5_interface_test_gravel(void)
{
    neural_v5_set_mock_data(0.3f, 0.2f, 0.15f, 0.5f);
    neural_v5_set_mock_convergence(0.85f);
}

void neural_v5_interface_test_conveyor(void)
{
    neural_v5_set_mock_data(0.5f, 0.4f, 0.2f, 0.3f);
    neural_v5_set_mock_convergence(0.75f);
}

void neural_v5_interface_test_impulse(void)
{
    neural_v5_set_mock_data(0.2f, 0.6f, 0.1f, 0.2f);
    neural_v5_set_mock_convergence(0.70f);
}

void neural_v5_interface_print_status(void)
{
    printf("\n[Neural-v5 Interface Status]\n");
    printf("  IMU Variance: %.4f\n", g_mock_imu_variance);
    printf("  Fall Risk: %.4f\n", g_mock_fall_risk);
    printf("  Consensus Div: %.4f\n", g_mock_consensus_div);
    printf("  Balance Margin: %.4f\n", g_mock_balance_margin);
    printf("  Convergence: %.4f\n", g_mock_convergence_score);
}

#endif // NEURAL_V5_TEST_MODE
