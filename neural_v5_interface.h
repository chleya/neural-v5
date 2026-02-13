/**
 * neural_v5_interface.h - 外部接口头文件
 * 
 * 文件: neural_v5_interface.h
 * 版本: v1.0
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * 说明:
 *  此文件定义Neural-v5与外部系统(v5_posture_core, v5_evo_sync)的接口
 * ============================================================================
 */

#ifndef NEURAL_V5_INTERFACE_H
#define NEURAL_V5_INTERFACE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 测试模式开关
 * ============================================================================ */

// 如果要使用模拟数据进行测试，定义此宏
// #define NEURAL_V5_TEST_MODE

/* ============================================================================
 * 数据结构定义 (与v5_posture_core保持一致)
 * ============================================================================ */

// 摔倒风险结构体 (来自v5_posture_core)
typedef struct {
    float current_risk;       // 当前风险 (0~1)
    uint8_t trend;           // 趋势 (0=上升, 1=稳定, 2=恢复)
    uint32_t time_to_fall_ms;// 预计摔倒时间
} fall_risk_t;

// 平衡向量结构体 (来自v5_posture_core)
typedef struct {
    float fused_ax, fused_ay, fused_az;       // 融合加速度
    float angular_velocity_x, angular_velocity_y; // 角速度
    float tilt_x, tilt_y;                       // 倾斜角
    float zmp_x, zmp_y;                         // ZMP位置
    uint8_t zmp_status;                         // ZMP状态
    float balance_margin;                       // 平衡余量 (0~1)
} balance_vector_t;

// 共识状态结构体 (来自v5_posture_core)
typedef struct {
    float consensus_roll;
    float consensus_pitch;
    float target_roll;
    float target_pitch;
    uint8_t valid_sensors;       // 有效传感器数量
    float total_confidence;       // 总置信度
    float trust_weight;          // 信任权重
    uint32_t emergency_interventions; // 紧急干预次数
    uint32_t isolated_sensors;   // 隔离传感器数
    uint64_t sample_count;       // 样本数
    float avg_confidence;        // 平均置信度
} consensus_state_t;

// Evo-Sync状态结构体 (来自v5_evo_sync)
typedef struct {
    uint8_t state;              // 同步状态
    float trust_weight;         // 信任权重
    uint32_t round_count;       // 轮次计数
    float convergence_score;     // 收敛分数
} evo_sync_state_t;

// 姿态状态枚举 (来自v5_posture_core)
typedef enum {
    POSTURE_STABLE = 0,     // 稳定
    POSTURE_TILTING,        // 倾斜中
    POSTURE_CRITICAL,       // 危险
    POSTURE_FALLING,        // 摔倒中
} posture_state_t;

/* ============================================================================
 * v5_posture_core 接口函数
 * ============================================================================ */

/**
 * v5_posture_get_imu_variance - 获取IMU融合方差
 * 
 * @return: 4个IMU的方差均值 (0~1)
 * @note: 从v5_posture_core的balance_vector计算
 */
float v5_posture_get_imu_variance(void);

/**
 * v5_posture_get_consensus_divergence - 获取共识分歧度
 * 
 * @return: 传感器间的信任分歧 (0~1)
 * @note: 从v5_posture_core的consensus_state计算
 */
float v5_posture_get_consensus_divergence(void);

/**
 * v5_posture_get_fall_risk - 获取摔倒风险
 * 
 * @return: 摔倒风险结构体
 * @note: 直接从v5_posture_core获取
 */
fall_risk_t v5_posture_get_fall_risk(void);

/**
 * v5_posture_get_balance_vector - 获取平衡向量
 * 
 * @return: 平衡向量结构体
 * @note: 直接从v5_posture_core获取
 */
balance_vector_t v5_posture_get_balance_vector(void);

/**
 * v5_posture_get_consensus - 获取共识状态
 * 
 * @return: 共识状态结构体
 * @note: 直接从v5_posture_core获取
 */
consensus_state_t v5_posture_get_consensus(void);

/**
 * v5_posture_get_state - 获取完整姿态状态
 * 
 * @return: 姿态状态枚举
 */
posture_state_t v5_posture_get_state(void);

/* ============================================================================
 * v5_evo_sync 接口函数
 * ============================================================================ */

/**
 * v5_evo_sync_set_params - 设置Evo-Sync参数
 * 
 * @param lr_multiplier: 学习率乘数 (0.5~2.0)
 * @param entropy_rate: 熵增速度 (0.5~2.0)
 * @note: 将Neural-v5的输出传递给Evo-Sync
 */
void v5_evo_sync_set_params(float lr_multiplier, float entropy_rate);

/**
 * v5_evo_sync_get_total_weight - 获取总权重
 * 
 * @return: 当前共识的总权重
 */
float v5_evo_sync_get_total_weight(void);

/**
 * v5_evo_sync_get_consensus_stability - 获取共识稳定性
 * 
 * @return: 共识稳定性 (0~1)
 */
float v5_evo_sync_get_consensus_stability(void);

/**
 * v5_evo_sync_get_convergence_score - 获取收敛分数
 * 
 * @return: 收敛分数 (0~1)
 */
float v5_evo_sync_get_convergence_score(void);

/* ============================================================================
 * 硬件抽象层接口函数
 * ============================================================================ */

/**
 * v5_hal_get_tick_ms - 获取当前时间(毫秒)
 * 
 * @return: 当前时间戳
 * @note: 需要根据平台实现 (STM32: HAL_GetTick())
 */
uint32_t v5_hal_get_tick_ms(void);

/**
 * v5_hal_delay_ms - 毫秒延时
 * 
 * @param ms: 延时毫秒数
 * @note: 需要根据平台实现 (STM32: HAL_Delay())
 */
void v5_hal_delay_ms(uint32_t ms);

/* ============================================================================
 * 测试辅助函数 (仅在TEST_MODE下有效)
 * ============================================================================ */

#ifdef NEURAL_V5_TEST_MODE

/**
 * neural_v5_set_mock_data - 设置模拟数据
 * 
 * @param variance: IMU方差
 * @param risk: 摔倒风险
 * @param consensus: 共识分歧
 * @param margin: 平衡余量
 */
void neural_v5_set_mock_data(float variance, float risk, float consensus, float margin);

/**
 * neural_v5_set_mock_convergence - 设置模拟收敛分数
 * 
 * @param score: 收敛分数
 */
void neural_v5_set_mock_convergence(float score);

/**
 * neural_v5_interface_test_smooth_floor - 设置平滑地面测试场景
 */
void neural_v5_interface_test_smooth_floor(void);

/**
 * neural_v5_interface_test_gravel - 设置碎石地测试场景
 */
void neural_v5_interface_test_gravel(void);

/**
 * neural_v5_interface_test_conveyor - 设置传送带测试场景
 */
void neural_v5_interface_test_conveyor(void);

/**
 * neural_v5_interface_test_impulse - 设置推力测试场景
 */
void neural_v5_interface_test_impulse(void);

/**
 * neural_v5_interface_print_status - 打印当前接口状态
 */
void neural_v5_interface_print_status(void);

#endif // NEURAL_V5_TEST_MODE

#ifdef __cplusplus
}
#endif

#endif // NEURAL_V5_INTERFACE_H
