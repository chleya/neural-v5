/**
 * neural_v5_types.h - Neural-v5 数据结构定义
 * 
 * 文件: neural_v5_types.h
 * 版本: v2.0 (P2 语义扩展)
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * P2 变更:
 *  - neural_state_t: 4维 → 5维 (新增 obstacle_proximity)
 *  - neural_control_t: 保持 2维输出
 * ============================================================================
 */

#ifndef NEURAL_V5_TYPES_H
#define NEURAL_V5_TYPES_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 宏定义
 * ============================================================================ */

// P2.1: 维度扩展 (4→5)
#define NEURAL_INPUT_DIM       5       // P2.1: 从4维扩展到5维
#define NEURAL_OUTPUT_DIM      2       // 输出: lr, entropy
#define NEURAL_WEIGHT_CNT      10      // P2.1: 5×2 = 10个权重

// P2.1: 权重索引定义
#define W_IDX_SENSOR_VAR_LR       0   // sensor_variance → lr
#define W_IDX_SENSOR_VAR_ENT      1   // sensor_variance → entropy
#define W_IDX_FALL_RISK_LR        2   // fall_risk_trend → lr
#define W_IDX_FALL_RISK_ENT       3   // fall_risk_trend → entropy
#define W_IDX_CONSENSUS_LR        4   // consensus_offset → lr
#define W_IDX_CONSENSUS_ENT       5   // consensus_offset → entropy
#define W_IDX_BALANCE_LR          6   // balance_margin → lr
#define W_IDX_BALANCE_ENT         7   // balance_margin → entropy
#define W_IDX_OBSTACLE_LR         8   // P2.1新增: obstacle → lr
#define W_IDX_OBSTACLE_ENT        9   // P2.1新增: obstacle → entropy

// 参数范围
#define LR_MIN              0.5f
#define LR_MAX              2.0f
#define ENTROPY_MIN         0.5f
#define ENTROPY_MAX         2.0f

// 奖励权重 (P2更新)
#define REWARD_RISK_WEIGHT          2.0f    // 摔倒风险权重
#define REWARD_CONSENSUS_WEIGHT     1.0f    // 共识奖励
#define REWARD_JITTER_WEIGHT        0.5f    // 输出抖动惩罚
#define REWARD_OBSTACLE_WEIGHT      1.5f    // P2: 障碍物惩罚 (新增)

/* ============================================================================
 * 数据结构定义 (P2更新)
 * ============================================================================ */

/**
 * neural_state_t - Neural-v5 输入状态
 * 
 * P2变更:
 *  - 新增 obstacle_proximity: 障碍物逼近度 (0.0~1.0)
 */
typedef struct {
    // ========== 原有4维 ==========
    
    /** @brief IMU方差 (0~1) */
    float sensor_variance;
    
    /** @brief 摔倒风险趋势 (-1=恢复, 0=稳定, 1=上升) */
    float fall_risk_trend;
    
    /** @brief 共识偏移 (0=完全共识, 1=完全分歧) */
    float consensus_offset;
    
    /** @brief 平衡余量 (0=临界, 1=安全) */
    float balance_margin;
    
    // ========== P2新增: 第5维 ==========
    
    /** @brief 障碍物逼近度 (0.0=无障碍, 1.0=极近) 
     *  @note 由 v5_hal_ultrasonic_get_obstacle_score() 提供
     */
    float obstacle_proximity;
    
} neural_state_t;

/**
 * neural_control_t - Neural-v5 输出控制
 */
typedef struct {
    /** @brief 学习率乘数 (0.5~2.0)
     *  @note >1.0: 激进模式, <1.0: 保守模式
     */
    float lr_multiplier;
    
    /** @brief 熵增率 (0.5~2.0)
     *  @note >1.0: 高阻尼(谨慎), <1.0: 低阻尼(激进)
     */
    float entropy_rate;
    
} neural_control_t;

/**
 * neural_weights_t - 权重矩阵 (128字节)
 * 
 * P2说明:
 *  - W[0][*]: sensor_variance → {lr, entropy}
 *  - W[1][*]: fall_risk_trend → {lr, entropy}
 *  - W[2][*]: consensus_offset → {lr, entropy}
 *  - W[3][*]: balance_margin → {lr, entropy}
 *  - W[4][*]: obstacle_proximity → {lr, entropy} (P2新增)
 */
typedef struct {
    float w[W_ROWS][W_COLS];  // 5×2 = 10个权重
    float b[W_COLS];          // 2个偏置
    
} neural_weights_t;

/**
 * neural_config_t - 配置参数
 */
typedef struct {
    float lr;              // 学习率
    float exploration;     // 探索强度
    float weight_min;      // 权重下限
    float weight_max;      // 权重上限
    
} neural_config_t;

/**
 * neural_stats_t - 运行时统计
 */
typedef struct {
    uint32_t tick_count;
    float last_reward;
    float smoothed_reward;
    uint32_t update_count;
    float avg_lr;
    float avg_entropy;
    
} neural_stats_t;

#ifdef __cplusplus
}
#endif

#endif // NEURAL_V5_TYPES_H
