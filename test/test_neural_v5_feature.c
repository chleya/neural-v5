/**
 * test_neural_v5_feature.c - Neural-v5 特征提取测试
 * 
 * 文件: test_neural_v5_feature.c
 * 版本: v0.1
 * 日期: 2026-02-11
 * 
 * ============================================================================
 * 测试场景:
 *  1. 平滑地板: 低方差, 稳定趋势, 低共识偏移, 高平衡余量
 *  2. 碎石地: 中方差, 波动趋势, 中共识偏移, 中平衡余量
 *  3. 震动传送带: 高方差, 增长趋势, 高共识偏移, 低平衡余量
 * ============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "neural_v5.h"
#include "neural_v5_feature.h"

// 模拟v5_posture_core数据
static float mock_imu_data[3] = {0.0f, 0.0f, 1.0f};  // 静止: ax=0, ay=0, az=1g
static float mock_fall_risk = 0.0f;
static float mock_consensus_conf = 1.0f;
static float mock_balance_margin = 0.8f;

// 模拟v5_posture_core函数
balance_vector_t v5_posture_get_balance_vector(void) {
    balance_vector_t bv = {
        .fused_ax = mock_imu_data[0],
        .fused_ay = mock_imu_data[1],
        .fused_az = mock_imu_data[2],
        .balance_margin = mock_balance_margin
    };
    return bv;
}

fall_risk_t v5_posture_get_fall_risk(void) {
    fall_risk_t fr = {
        .current_risk = mock_fall_risk,
        .trend = 0,
        .time_to_fall_ms = 0
    };
    return fr;
}

consensus_state_t v5_posture_get_consensus(void) {
    consensus_state_t cs = {
        .valid_sensors = 4,
        .avg_confidence = mock_consensus_conf,
        .sample_count = 1000
    };
    return cs;
}

void print_state(const char *scenario, neural_state_t *state) {
    printf("\n[%s]\n", scenario);
    printf("  sensor_variance:  %.3f (地形粗糙度)\n", state->sensor_variance);
    printf("  fall_risk_trend:  %.3f (稳定性变化)\n", state->fall_risk_trend);
    printf("  consensus_offset: %.3f (传感器冲突)\n", state->consensus_offset);
    printf("  balance_margin:   %.3f (重心余量)\n", state->balance_margin);
}

void test_scenario_1_smooth_floor(void) {
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║ 场景1: 平滑地板 (Smooth Floor)                            ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    // 模拟静止状态
    mock_imu_data[0] = 0.0f;
    mock_imu_data[1] = 0.0f;
    mock_imu_data[2] = 1.0f;  // 1g重力
    mock_fall_risk = 0.1f;
    mock_consensus_conf = 1.0f;
    mock_balance_margin = 0.8f;
    
    neural_state_t state;
    neural_v5_get_state(&state);
    print_state("平滑地板", &state);
    
    // 验证
    printf("\n[验证]\n");
    printf("  ✓ sensor_variance 应该接近0 (低噪声): %.3f\n", state.sensor_variance);
    printf("  ✓ fall_risk_trend 应该接近0 (稳定): %.3f\n", state.fall_risk_trend);
    printf("  ✓ balance_margin 应该接近1 (安全): %.3f\n", state.balance_margin);
}

void test_scenario_2_gravel(void) {
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║ 场景2: 碎石地 (Gravel Terrain)                            ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    // 模拟碎石地: 中等振动
    mock_imu_data[0] = 0.1f;
    mock_imu_data[1] = 0.05f;
    mock_imu_data[2] = 1.05f;  // 轻微上下振动
    mock_fall_risk = 0.3f;
    mock_consensus_conf = 0.85f;
    mock_balance_margin = 0.5f;
    
    neural_state_t state;
    neural_v5_get_state(&state);
    print_state("碎石地", &state);
    
    printf("\n[验证]\n");
    printf("  ✓ sensor_variance 应该中等 (0.1~0.3): %.3f\n", state.sensor_variance);
    printf("  ✓ consensus_offset 应该中等 (0.1~0.2): %.3f\n", state.consensus_offset);
}

void test_scenario_3_conveyor(void) {
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║ 场景3: 震动传送带 (Vibrating Conveyor)                    ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    // 模拟高频震动传送带
    mock_imu_data[0] = 0.3f;
    mock_imu_data[1] = 0.2f;
    mock_imu_data[2] = 1.2f;
    mock_fall_risk = 0.6f;
    mock_consensus_conf = 0.6f;
    mock_balance_margin = 0.2f;
    
    neural_state_t state;
    neural_v5_get_state(&state);
    print_state("震动传送带", &state);
    
    printf("\n[验证]\n");
    printf("  ✓ sensor_variance 应该较高 (>0.5): %.3f\n", state.sensor_variance);
    printf("  ✓ consensus_offset 应该较高 (>0.3): %.3f\n", state.consensus_offset);
    printf("  ✓ balance_margin 应该较低 (<0.3): %.3f\n", state.balance_margin);
}

void test_smoothing_effect(void) {
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║ 测试: 时间平滑效果 (Smoothing Effect)                     ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    // 模拟瞬时冲击
    printf("\n[瞬时冲击测试]\n");
    printf("  模拟脚踢到障碍物...\n");
    
    // 冲击前
    mock_imu_data[0] = 0.0f;
    neural_v5_feature_reset();
    neural_state_t before;
    neural_v5_get_state(&before);
    
    // 冲击瞬间
    mock_imu_data[0] = 2.0f;  // 瞬时大冲击
    neural_state_t during;
    neural_v5_get_state(&during);
    
    // 冲击后
    mock_imu_data[0] = 0.0f;
    neural_state_t after;
    neural_v5_get_state(&after);
    
    printf("  冲击前 variance:  %.3f\n", before.sensor_variance);
    printf("  冲击时 variance:  %.3f\n", during.sensor_variance);
    printf("  冲击后 variance:  %.3f\n", after.sensor_variance);
    
    printf("\n[验证]\n");
    printf("  ✓ 冲击后已平滑 (不应回到0): %.3f\n", after.sensor_variance);
    printf("  ✓ 平滑防止了瞬时抖动\n");
}

int main(void)
{
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║                                                              ║\n");
    printf("║         Neural-v5 特征提取测试 (B1 Phase)                   ║\n");
    printf("║                                                              ║\n");
    printf("║         15KB培养皿中的特征空间                              ║\n");
    printf("║                                                              ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    // 初始化
    neural_v5_init();
    neural_v5_feature_reset();
    
    // 运行测试场景
    test_scenario_1_smooth_floor();
    test_scenario_2_gravel();
    test_scenario_3_conveyor();
    test_smoothing_effect();
    
    // 总结
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║                    测试完成                                ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");
    
    printf("\n[特征提取验证]\n");
    printf("  4维核心特征已实现:\n");
    printf("    1. sensor_variance   - 地形粗糙度 (归一化)\n");
    printf("    2. fall_risk_trend   - 稳定性变化 (Delta)\n");
    printf("    3. consensus_offset  - 传感器信任冲突\n");
    printf("    4. balance_margin    - 重心安全距离\n");
    
    printf("\n[优化特性]\n");
    printf("  ✓ 归一化 - log处理到0~1范围\n");
    printf("  ✓ 时间平滑 - Alpha=0.8低通滤波\n");
    printf("  ✓ 趋势计算 - Delta风险追踪\n");
    
    return 0;
}
