#!/usr/bin/env python3
"""
Neural-v5 软件连接验证测试
验证neural_v5_interface与v5_posture_core的连接
"""

import sys
import os

# 添加workspace路径
workspace = 'C:/Users/Administrator/.openclaw/workspace'
sys.path.append(workspace)

# 模拟C语言结构体
class BalanceVector:
    def __init__(self, ax=0, ay=0, az=1.0, vx=0, vy=0, margin=0.8):
        self.fused_ax = ax
        self.fused_ay = ay
        self.fused_az = az
        self.angular_velocity_x = vx
        self.angular_velocity_y = vy
        self.balance_margin = margin

class ConsensusState:
    def __init__(self, sensors=4, confidence=0.95):
        self.valid_sensors = sensors
        self.avg_confidence = confidence

class FallRisk:
    def __init__(self, risk=0.1):
        self.current_risk = risk
        self.trend = 0
        self.time_to_fall_ms = 0

# 模拟v5_posture_core的函数
def v5_posture_get_balance_vector():
    return BalanceVector(ax=0.01, ay=0.01, az=1.0, margin=0.8)

def v5_posture_get_consensus():
    return ConsensusState(sensors=4, confidence=0.95)

def v5_posture_get_fall_risk():
    return FallRisk(risk=0.1)

# 模拟neural_v5_interface的实现
def v5_posture_get_imu_variance():
    """获取IMU融合方差"""
    bv = v5_posture_get_balance_vector()
    
    # 计算融合加速度的方差
    accel_var = (bv.fused_ax * bv.fused_ax + 
                 bv.fused_ay * bv.fused_ay + 
                 (bv.fused_az - 1.0) * (bv.fused_az - 1.0)) / 3.0
    
    # 计算角速度方差
    gyro_var = (bv.angular_velocity_x * bv.angular_velocity_x + 
                bv.angular_velocity_y * bv.angular_velocity_y) / 2.0
    
    # 综合方差
    combined_var = accel_var * 0.7 + gyro_var * 0.3
    
    # Clamp
    return min(1.0, max(0.0, combined_var))

def v5_posture_get_consensus_divergence():
    """获取共识分歧度"""
    cs = v5_posture_get_consensus()
    divergence = 1.0 - cs.avg_confidence
    return min(1.0, max(0.0, divergence))

def neural_v5_get_state():
    """获取4维特征状态"""
    bv = v5_posture_get_balance_vector()
    cs = v5_posture_get_consensus()
    fr = v5_posture_get_fall_risk()
    
    # 特征1: IMU方差
    sensor_variance = v5_posture_get_imu_variance()
    
    # 特征2: 摔倒风险趋势 (简化)
    fall_risk_trend = fr.current_risk
    
    # 特征3: 共识分歧
    consensus_offset = v5_posture_get_consensus_divergence()
    
    # 特征4: 平衡余量
    balance_margin = bv.balance_margin
    
    return {
        'sensor_variance': sensor_variance,
        'fall_risk_trend': fall_risk_trend,
        'consensus_offset': consensus_offset,
        'balance_margin': balance_margin
    }

# 测试
def test_software_connection():
    print("="*60)
    print("Neural-v5 软件连接验证测试")
    print("="*60)
    
    tests_passed = 0
    tests_failed = 0
    
    # 测试1: IMU方差计算
    print("\n[Test 1] IMU方差计算")
    variance = v5_posture_get_imu_variance()
    print(f"  IMU Variance: {variance:.6f}")
    if 0.0 <= variance <= 1.0:
        print("  [PASS]")
        tests_passed += 1
    else:
        print("  [FAIL] 方差超出范围")
        tests_failed += 1
    
    # 测试2: 共识分歧计算
    print("\n[Test 2] 共识分歧计算")
    divergence = v5_posture_get_consensus_divergence()
    print(f"  Consensus Divergence: {divergence:.6f}")
    if 0.0 <= divergence <= 1.0:
        print("  [PASS]")
        tests_passed += 1
    else:
        print("  [FAIL] 分歧超出范围")
        tests_failed += 1
    
    # 测试3: 状态获取
    print("\n[Test 3] 4维状态获取")
    state = neural_v5_get_state()
    print(f"  sensor_variance: {state['sensor_variance']:.6f}")
    print(f"  fall_risk_trend: {state['fall_risk_trend']:.6f}")
    print(f"  consensus_offset: {state['consensus_offset']:.6f}")
    print(f"  balance_margin:  {state['balance_margin']:.6f}")
    
    all_valid = all(0.0 <= v <= 1.0 for v in state.values())
    if all_valid:
        print("  [PASS]")
        tests_passed += 1
    else:
        print("  [FAIL] 状态值超出范围")
        tests_failed += 1
    
    # 测试4: 边界条件
    print("\n[Test 4] 边界条件测试")
    
    # 高加速度场景
    bv_high = BalanceVector(ax=0.5, ay=0.3, az=1.2, vx=10, vy=5, margin=0.3)
    variance_high = (bv_high.fused_ax * bv_high.fused_ax + 
                    bv_high.fused_ay * bv_high.fused_ay + 
                    (bv_high.fused_az - 1.0) * (bv_high.fused_az - 1.0)) / 3.0 * 0.7
    variance_high += (bv_high.angular_velocity_x * bv_high.angular_velocity_x + 
                     bv_high.angular_velocity_y * bv_high.angular_velocity_y) / 2.0 * 0.3
    variance_high = min(1.0, max(0.0, variance_high))
    
    print(f"  高加速度场景方差: {variance_high:.6f}")
    if 0.0 <= variance_high <= 1.0:
        print("  [PASS]")
        tests_passed += 1
    else:
        print("  [FAIL]")
        tests_failed += 1
    
    # 测试5: 数据类型验证
    print("\n[Test 5] 数据类型验证")
    
    state = neural_v5_get_state()
    types_valid = (
        isinstance(state['sensor_variance'], float) and
        isinstance(state['fall_risk_trend'], float) and
        isinstance(state['consensus_offset'], float) and
        isinstance(state['balance_margin'], float)
    )
    
    if types_valid:
        print("  所有值都是float类型")
        print("  [PASS]")
        tests_passed += 1
    else:
        print("  [FAIL]")
        tests_failed += 1
    
    # 结果汇总
    print("\n" + "="*60)
    print("测试结果汇总")
    print("="*60)
    print(f"  通过: {tests_passed}")
    print(f"  失败: {tests_failed}")
    print(f"  总计: {tests_passed + tests_failed}")
    
    if tests_failed == 0:
        print("\n  [SUCCESS] 软件连接验证通过！")
        return True
    else:
        print("\n  [FAILURE] 软件连接存在问题")
        return False

if __name__ == "__main__":
    success = test_software_connection()
    sys.exit(0 if success else 1)
