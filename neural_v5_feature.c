/**
 * neural_v5_feature.c - Neural-v5 特征提取器 (P2阶段更新)
 * 
 * 文件: neural_v5_feature.c
 * 版本: v2.0 (P2 语义扩展)
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * P2变更:
 *  - 从4维扩展到5维
 *  - 新增: obstacle_proximity (障碍物逼近度)
 *  - 来源: v5_hal_ultrasonic_get_obstacle_score()
 * ============================================================================
 * B1阶段: 特征空间 (Feature Space)
 * 
 * 功能: 从L0本能层提取5维核心特征
 * - sensor_variance: 地形粗糙度 (IMU方差)
 * - fall_risk_trend: 稳定性变化 (Delta)
 * - consensus_offset: 传感器信任冲突
 * - balance_margin: 重心安全距离
 * - obstacle_proximity: 障碍物逼近度 (P2新增)
 * 
 * 设计原则:
 * - 归一化: v5_fast_log处理到0~1
 * - 时间平滑: 低通滤波(Alpha=0.8)
 * ============================================================================
 */

#include "neural_v5_feature.h"
#include "v5_posture_core.h"
#include "neural_v5_interface.h"  // P2: 超声波接口
#include <math.h>
#include <string.h>

/* ============================================================================
 * 静态状态
 * ============================================================================ */

// 特征历史 (用于平滑)
static neural_state_t g_feature_history[FEATURE_HISTORY_SIZE];
static uint8_t g_feature_history_head = 0;
static uint8_t g_feature_history_count = 0;

// 上次摔倒风险 (用于趋势计算)
static float g_last_fall_risk = 0.0f;

// IMU方差历史 (用于计算标准差)
static float g_imu_variance_history[FEATURE_HISTORY_SIZE];
static uint8_t g_imu_variance_head = 0;

/* ============================================================================
 * P2新增: 超声波平滑
 * ============================================================================ */

// 超声波历史 (用于平滑障碍物分数)
static float g_obstacle_history[FEATURE_HISTORY_SIZE];
static uint8_t g_obstacle_history_head = 0;
static uint8_t g_obstacle_history_count = 0;

/* ============================================================================
 * 特征提取主函数 (P2更新)
 * ============================================================================ */

/**
 * neural_v5_get_state - 获取5维神经特征
 * 
 * P2更新: 新增 obstacle_proximity
 * 
 * 从L0本能层提取并处理5个核心特征:
 * 1. sensor_variance: 地形粗糙度 (归一化到0~1)
 * 2. fall_risk_trend: 稳定性变化 (-1~+1)
 * 3. consensus_offset: 传感器信任冲突 (0~1)
 * 4. balance_margin: 重心安全距离 (0~1)
 * 5. obstacle_proximity: 障碍物逼近度 (0~1) (P2新增)
 * 
 * @param state: 输出特征结构体
 */
void neural_v5_get_state(neural_state_t *state)
{
    neural_state_t raw_state = {0};
    
    // ========== 特征1: sensor_variance (地形粗糙度) ==========
    raw_state.sensor_variance = _compute_imu_variance();
    raw_state.sensor_variance = _normalize_log(raw_state.sensor_variance);
    
    // ========== 特征2: fall_risk_trend (稳定性变化) ==========
    float current_risk = v5_posture_get_fall_risk().current_risk;
    raw_state.fall_risk_trend = current_risk - g_last_fall_risk;
    g_last_fall_risk = current_risk;
    
    if (raw_state.fall_risk_trend > 1.0f) raw_state.fall_risk_trend = 1.0f;
    if (raw_state.fall_risk_trend < -1.0f) raw_state.fall_risk_trend = -1.0f;
    
    // ========== 特征3: consensus_offset (传感器信任冲突) ==========
    raw_state.consensus_offset = _compute_consensus_divergence();
    raw_state.consensus_offset = _normalize_clamp(raw_state.consensus_offset, 0.0f, 1.0f);
    
    // ========== 特征4: balance_margin (重心安全距离) ==========
    raw_state.balance_margin = v5_posture_get_balance_vector().balance_margin;
    
    // ========== P2新增: 特征5: obstacle_proximity (障碍物逼近度) ==========
    // 从超声波获取障碍物分数 (0.0=无障碍, 1.0=极近)
    raw_state.obstacle_proximity = _compute_obstacle_proximity();
    
    // ========== 时间平滑 (低通滤波) ==========
    _smooth_state(&raw_state, state);
}

/* ============================================================================
 * 内部辅助函数
 * ============================================================================ */

/**
 * _compute_imu_variance - 计算IMU融合方差
 * 
 * 计算4个IMU的ax/ay/az在最近窗口内的标准差
 */
static float _compute_imu_variance(void)
{
    // 更新IMU方差历史
    float current_variance = _get_current_imu_variance();
    g_imu_variance_history[g_imu_variance_head] = current_variance;
    g_imu_variance_head = (g_imu_variance_head + 1) % FEATURE_HISTORY_SIZE;
    
    // 计算窗口内的方差均值
    float sum = 0.0f;
    uint8_t count = 0;
    
    for (uint8_t i = 0; i < FEATURE_HISTORY_SIZE; i++) {
        if (g_imu_variance_history[i] >= 0) {  // 有效值
            sum += g_imu_variance_history[i];
            count++;
        }
    }
    
    return (count > 0) ? (sum / count) : 0.0f;
}

/**
 * _get_current_imu_variance - 获取当前IMU方差
 * 
 * 从v5_posture_core获取4个IMU的融合方差
 */
static float _get_current_imu_variance(void)
{
    // TODO: 从v5_posture_core获取真实数据
    // 模拟: 返回当前融合后的IMU方差
    
    balance_vector_t bv = v5_posture_get_balance_vector();
    
    // 计算加速度方差 (ax, ay, az)
    float var_ax = (bv.fused_ax - 0.0f) * (bv.fused_ax - 0.0f);
    float var_ay = (bv.fused_ay - 0.0f) * (bv.fused_ay - 0.0f);
    float var_az = (bv.fused_az - 1.0f) * (bv.fused_az - 1.0f);  // 假设1g为静止
    
    return var_ax + var_ay + var_az;
}

/**
 * _compute_consensus_divergence - 计算共识偏移
 * 
 * 提取贝叶斯模型中"异见传感器"的权重占比
 */
static float _compute_consensus_divergence(void)
{
    // TODO: 从v5_trust_core获取真实数据
    // 模拟: 返回当前共识分歧度
    
    consensus_state_t cs = v5_posture_get_consensus();
    
    // 计算有效传感器与总传感器的偏差
    float deviation = 0.0f;
    
    if (cs.valid_sensors > 0) {
        // 理想信任应为1.0，计算实际偏差
        float ideal_trust = 1.0f;
        float actual_trust = cs.avg_confidence;
        deviation = fabsf(ideal_trust - actual_trust);
    }
    
    return deviation;
}

/**
 * _normalize_log - 对数归一化
 * 
 * 将x从[0, +∞)映射到[0, 1]
 * 使用log(1+x)避免log(0)问题
 */
static float _normalize_log(float x)
{
    if (x <= 0.0f) return 0.0f;
    
    // log(1+x) 归一化
    // 假设最大期望方差为100 (剧烈震动)
    float normalized = logf(1.0f + x) / logf(101.0f);
    
    return _normalize_clamp(normalized, 0.0f, 1.0f);
}

/**
 * _normalize_clamp - 钳制归一化
 * 
 * 将x钳制到[min, max]后归一化到[0, 1]
 */
static float _normalize_clamp(float x, float min_val, float max_val)
{
    if (x < min_val) return 0.0f;
    if (x > max_val) return 1.0f;
    return (x - min_val) / (max_val - min_val);
}

/**
 * _smooth_state - 时间平滑 (低通滤波)
 * 
 * Alpha = 0.8: 80%当前值 + 20%历史值
 * 防止瞬时冲击造成特征剧烈抖动
 */
static void _smooth_state(const neural_state_t *raw, neural_state_t *smoothed)
{
    const float alpha = FEATURE_SMOOTH_ALPHA;  // 0.8
    
    // 存储到历史
    g_feature_history[g_feature_history_head] = *raw;
    g_feature_history_head = (g_feature_history_head + 1) % FEATURE_HISTORY_SIZE;
    if (g_feature_history_count < FEATURE_HISTORY_SIZE) {
        g_feature_history_count++;
    }
    
    // 计算平滑值 (指数移动平均)
    smoothed->sensor_variance = _ema(raw->sensor_variance, 
                                     g_feature_history[(g_feature_history_head + FEATURE_HISTORY_SIZE - 1) % FEATURE_HISTORY_SIZE].sensor_variance,
                                     alpha);
    
    smoothed->fall_risk_trend = _ema(raw->fall_risk_trend,
                                     g_feature_history[(g_feature_history_head + FEATURE_HISTORY_SIZE - 1) % FEATURE_HISTORY_SIZE].fall_risk_trend,
                                     alpha);
    
    smoothed->consensus_offset = _ema(raw->consensus_offset,
                                      g_feature_history[(g_feature_history_head + FEATURE_HISTORY_SIZE - 1) % FEATURE_HISTORY_SIZE].consensus_offset,
                                      alpha);
    
    smoothed->balance_margin = _ema(raw->balance_margin,
                                    g_feature_history[(g_feature_history_head + FEATURE_HISTORY_SIZE - 1) % FEATURE_HISTORY_SIZE].balance_margin,
                                    alpha);
}

/**
 * _ema - 指数移动平均
 */
static float _ema(float current, float last, float alpha)
{
    return alpha * current + (1.0f - alpha) * last;
}

/* ============================================================================
 * 调试功能
 * ============================================================================ */

/**
 * neural_v5_feature_debug_print - 打印特征调试信息
 */
void neural_v5_feature_debug_print(void)
{
    neural_state_t state;
    neural_v5_get_state(&state);
    
    printf("[Neural-v5 Feature] ");
    printf("var=%.3f ", state.sensor_variance);
    printf("trend=%.3f ", state.fall_risk_trend);
    printf("cons=%.3f ", state.consensus_offset);
    printf("margin=%.3f\n", state.balance_margin);
}

/**
 * neural_v5_feature_reset - 重置特征状态
 */
void neural_v5_feature_reset(void)
{
    memset(g_feature_history, 0, sizeof(g_feature_history));
    memset(g_imu_variance_history, -1, sizeof(g_imu_variance_history));  // -1表示无效
    memset(g_obstacle_history, 0, sizeof(g_obstacle_history));  // P2新增
    
    g_feature_history_head = 0;
    g_feature_history_count = 0;
    g_imu_variance_head = 0;
    g_obstacle_history_head = 0;
    g_obstacle_history_count = 0;
    g_last_fall_risk = 0.0f;
}

/* ============================================================================
 * P2新增: 障碍物逼近度计算
 * ============================================================================ */

/**
 * _compute_obstacle_proximity - 计算障碍物逼近度
 * 
 * P2新增函数
 * 从超声波获取障碍物分数，并进行平滑处理
 * 
 * @return: 障碍物逼近度 (0.0=无障碍, 1.0=极近)
 */
static float _compute_obstacle_proximity(void)
{
    // 从HAL层获取原始障碍物分数
    float raw_score = v5_hal_ultrasonic_get_obstacle_score();
    
    // 更新历史
    g_obstacle_history[g_obstacle_history_head] = raw_score;
    g_obstacle_history_head = (g_obstacle_history_head + 1) % FEATURE_HISTORY_SIZE;
    if (g_obstacle_history_count < FEATURE_HISTORY_SIZE) {
        g_obstacle_history_count++;
    }
    
    // 计算滑动平均
    float sum = 0.0f;
    uint8_t count = 0;
    for (uint8_t i = 0; i < g_obstacle_history_count; i++) {
        if (g_obstacle_history[i] >= 0) {
            sum += g_obstacle_history[i];
            count++;
        }
    }
    
    float smoothed_score = (count > 0) ? (sum / count) : 0.0f;
    
    return smoothed_score;
}

/**
 * neural_v5_feature_print_debug_extended - 打印调试信息 (P2扩展)
 * 
 * P2更新: 包含障碍物信息
 */
void neural_v5_feature_print_debug_extended(void)
{
    neural_state_t state;
    neural_v5_get_state(&state);
    
    printf("[Neural-v5 Feature (P2)] ");
    printf("var=%.3f ", state.sensor_variance);
    printf("trend=%.3f ", state.fall_risk_trend);
    printf("cons=%.3f ", state.consensus_offset);
    printf("margin=%.3f ", state.balance_margin);
    printf("obstacle=%.3f\n", state.obstacle_proximity);  // P2新增
}
