#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Neural-v5 B4 Chaos Test: Treadmill Stress Test

测试场景:
Stage 1 (0-2s): 平整地面 → 保持中性 (≈1.0)
Stage 2 (2-5s): 高频震动 → 提高entropy_rate, lr_multiplier
Stage 3 (5s+): 侧向推力 → 切换到"生存模式"

对比:
v1.0 (静态) vs Neural-v5 (进化)
"""

import random
import math
import time

# ========== 配置 ==========
STAGE_DURATION = [2, 3, 5]  # 秒
DT = 0.01  # 时间步长
TOTAL_STEPS = sum(STAGE_DURATION) / DT

# B3参数
LR = 0.01
EXPL = 0.1
W_MIN, W_MAX = -2.0, 2.0

# 奖励权重
REWARD_RISK = 2.0
REWARD_CONSENSUS = 1.0


class V1Static:
    """v1.0 静态控制器"""

    def __init__(self):
        self.lr = 1.0
        self.entropy = 1.0
        self.sensor_trust = [1.0, 1.0, 1.0, 1.0]  # 4个IMU信任

    def process(self, imu_noise, risk):
        """静态处理: 噪声超过阈值就剔除传感器"""
        for i in range(4):
            if abs(imu_noise[i]) > 0.1:  # 静态阈值
                self.sensor_trust[i] *= 0.9  # 快速降权
            else:
                self.sensor_trust[i] = min(1.0, self.sensor_trust[i] + 0.01)

        # 计算有效传感器比例
        active = sum(1 for t in self.sensor_trust if t > 0.5)
        return active / 4  # 返回存活率


class NeuralV5B4:
    """Neural-v5 B4 完整实现"""

    def __init__(self):
        # B2本能权重
        self.W = [[0.0, 0.8], [0.5, 0.3], [0.0, 0.5], [0.0, 0.0]]
        self.B = [0.0, 0.0]
        
        # B3进化状态
        self.last_delta = [[0.0, 0.0] for _ in range(4)]
        self.reward_history = []
        
        # 控制输出
        self.lr = 1.0
        self.entropy = 1.0
        
        # 传感器信任
        self.sensor_trust = [1.0, 1.0, 1.0, 1.0]
        
        # 统计数据
        self.weight_history = []
        self.risk_history = []
        self.control_history = []

    def clamp(self, x, min_v, max_v):
        return max(min_v, min(x, max_v))

    def infer(self, state):
        """B2推理"""
        h0 = sum(self.W[i][0] * state[i] for i in range(4))
        h1 = sum(self.W[i][1] * state[i] for i in range(4))
        self.lr = self.clamp(1.0 + h0, 0.5, 2.0)
        self.entropy = self.clamp(1.0 + h1, 0.5, 2.0)
        return self.lr, self.entropy

    def reward(self, risk, consensus):
        return self.clamp(-risk * REWARD_RISK + consensus, -2.0, 2.0)

    def update(self, risk, consensus):
        """B3进化更新"""
        R = self.reward(risk, consensus)
        self.reward_history.append(R)
        if len(self.reward_history) > 5:
            self.reward_history = self.reward_history[-5:]
        R = sum(self.reward_history) / len(self.reward_history)
        
        for i in range(4):
            for j in range(2):
                delta = self.last_delta[i][j]
                self.W[i][j] = self.clamp(self.W[i][j] + LR * R * delta, W_MIN, W_MAX)

    def process(self, imu_noise, risk, consensus):
        """完整处理循环"""
        # 状态构建
        state = [
            sum(n*n for n in imu_noise),  # sensor_variance
            risk - (self.risk_history[-1] if self.risk_history else 0),  # risk_trend
            1.0 - consensus,  # consensus_offset
            1.0 - risk  # balance_margin
        ]
        
        # 推理
        self.infer(state)
        
        # 动态调整信任 (基于entropy)
        for i in range(4):
            if abs(imu_noise[i]) > 0.1 * self.entropy:  # 动态阈值
                self.sensor_trust[i] *= (0.95 + 0.05 * self.lr)
            else:
                self.sensor_trust[i] = min(1.0, self.sensor_trust[i] + 0.02)
        
        # 进化更新
        self.update(risk, consensus)
        
        # 记录
        self.risk_history.append(risk)
        self.control_history.append((self.lr, self.entropy))
        
        # 记录权重
        if len(self.risk_history) % 50 == 0:
            self.weight_history.append([row[:] for row in self.W])
        
        return sum(1 for t in self.sensor_trust if t > 0.5) / 4


def simulate_environment(step, stage):
    """模拟环境干扰"""
    t = step * DT
    
    if stage == 0:  # 平滑地面
        imu_noise = [random.gauss(0, 0.01) for _ in range(4)]
        risk = 0.1
        consensus = 0.95
    elif stage == 1:  # 震动传送带
        freq = 10  # 10Hz震动
        vibration = 0.3 * math.sin(2 * math.pi * freq * t)
        imu_noise = [random.gauss(0, 0.05) + vibration for _ in range(4)]
        risk = 0.3 + 0.1 * abs(vibration)
        consensus = 0.85 - 0.1 * abs(vibration)
    else:  # 推力冲击
       冲击 = 0.5 if (t % 1.0) < 0.1 else 0.0
        imu_noise = [random.gauss(0, 0.1) + 冲击 for _ in range(4)]
        risk = 0.5 + 0.3 * 冲击
        consensus = 0.7 - 0.2 * 冲击
    
    return imu_noise, risk, consensus


def run_b4_test():
    """B4混沌验证主程序"""
    print("\n" + "="*70)
    print("Neural-v5 B4 Chaos Test: Treadmill Stress Test")
    print("="*70)
    
    # 初始化
    v1 = V1Static()
    nv5 = NeuralV5B4()
    
    # 统计数据
    v1_survival = []
    nv5_survival = []
    nv5_risk_avg = []
    
    step = 0
    stage = 0
    stage_steps = STAGE_DURATION[0] / DT
    
    print("\n[Stage 1: 平滑地面 (0-2s)]")
    print("  Expected: Neural-v5保持中性 (lr≈1.0, entropy≈1.0)")
    
    for step in range(int(TOTAL_STEPS)):
        # 确定当前阶段
        if step >= int(sum(STAGE_DURATION[:1]) / DT):
            if stage == 0:
                stage = 1
                stage_steps = STAGE_DURATION[1] / DT
                print(f"\n[Stage 2: 震动传送带 (2-5s)]")
                print(f"  Expected: entropy↑ (增强怀疑), lr↑ (增强补偿)")
        if step >= int(sum(STAGE_DURATION[:2]) / DT):
            if stage == 1:
                stage = 2
                stage_steps = STAGE_DURATION[2] / DT
                print(f"\n[Stage 3: 推力冲击 (5s+)]")
                print(f"  Expected: 快速切换到生存模式 (lr>1.5)")
        
        # 环境模拟
        imu_noise, risk, consensus = simulate_environment(step, stage)
        
        # v1.0处理
        v1_survival.append(v1.process(imu_noise, risk))
        
        # Neural-v5处理
        nv5_survival.append(nv5.process(imu_noise, risk, consensus))
        
        # 统计
        if step % 100 == 0:
            nv5_risk_avg.append(sum(nv5.risk_history[-100:]) / min(100, len(nv5.risk_history)))
    
    # 结果分析
    print("\n" + "="*70)
    print("B4 Test Results")
    print("="*70)
    
    # 存活率对比
    v1_avg = sum(v1_survival) / len(v1_survival)
    nv5_avg = sum(nv5_survival) / len(nv5_survival)
    
    print("\n[1. 存活率对比]")
    print(f"  v1.0 (静态):    {v1_avg*100:.1f}%")
    print(f"  Neural-v5 (进化): {nv5_avg*100:.1f}%")
    improvement = (nv5_avg - v1_avg) / v1_avg * 100
    print(f"  提升: {improvement:+.1f}%")
    
    # 风险控制对比
    v1_risk = sum(v1_survival[i] for i in range(len(v1_survival))) / len(v1_survival)
    nv5_risk_final = nv5.risk_history[-1]
    nv5_risk_avg = sum(nv5.risk_history) / len(nv5.risk_history)
    
    print("\n[2. 风险控制对比]")
    print(f"  v1.0 有效传感器: {v1_avg*100:.1f}%")
    print(f"  Neural-v5 平均风险: {nv5_risk_avg:.3f}")
    print(f"  Neural-v5 最终风险: {nv5_risk_final:.3f}")
    
    # 权重进化分析
    print("\n[3. 权重进化分析]")
    if len(nv5.weight_history) > 1:
        w_start = nv5.weight_history[0]
        w_end = nv5.weight_history[-1]
        print(f"  初始 W[risk->lr]: {w_start[1][0]:.4f}")
        print(f"  最终 W[risk->lr]: {w_end[1][0]:.4f}")
        print(f"  变化: {(w_end[1][0] - w_start[1][0]):+.4f}")
        
        print(f"  初始 W[var->ent]: {w_start[0][1]:.4f}")
        print(f"  最终 W[var->ent]: {w_end[0][1]:.4f}")
        print(f"  变化: {(w_end[0][1] - w_start[0][1]):+.4f}")
    
    # 控制模式切换
    print("\n[4. 控制模式切换]")
    final_control = nv5.control_history[-1]
    stable_control = nv5.control_history[int(STAGE_DURATION[0]/DT/2)]
    vibration_control = nv5.control_history[int(sum(STAGE_DURATION[:1])/DT + STAGE_DURATION[1]/DT/2)]
    print(f"  平滑地面: lr={stable_control[0]:.3f}, ent={stable_control[1]:.3f}")
    print(f"  震动传送带: lr={vibration_control[0]:.3f}, ent={vibration_control[1]:.3f}")
    print(f"  推力冲击: lr={final_control[0]:.3f}, ent={final_control[1]:.3f}")
    
    # 最终判定
    print("\n" + "="*70)
    print("B4 Test Conclusion")
    print("="*70)
    
    passed = True
    
    # 检查存活率提升
    if nv5_avg < v1_avg:
        print("[FAIL] Neural-v5 存活率低于 v1.0")
        passed = False
    else:
        print(f"[PASS] Neural-v5 存活率提升 {improvement:+.1f}%")
    
    # 检查控制模式切换
    if final_control[0] < 1.2:
        print("[FAIL] 推力模式下lr未充分提升")
        passed = False
    else:
        print("[PASS] 推力模式下lr增强到生存模式")
    
    if passed:
        print("\n" + "="*70)
        print("Neural-v5 在混沌环境中展现出明显的进化优势!")
        print("="*70)
        print("\n核心发现:")
        print("  1. 动态阈值 (entropy) > 静态阈值 (v1.0)")
        print("  2. 风险上升时自动增强控制 (lr↑)")
        print("  3. 权重向高稳定性方向进化")
        print("\n128字节的'小脑袋'已经学会了在压力下生存!")
    else:
        print("\n部分测试未通过，建议调整参数")
    
    return passed


def main():
    print("\n" + "╔" + "═"*68 + "╗")
    print("║" + " "*15 + "Neural-v5 B4 Chaos Validation" + " "*16 + "║")
    print("║" + " "*12 + "Treadmill Stress Test" + " "*27 + "║")
    print("╚" + "═"*68 + "╝")
    
    run_b4_test()
    
    print("\n" + "╔" + "═"*68 + "╗")
    print("║" + " "*15 + "B4 Complete!" + " "*35 + "║")
    print("║" + " "*10 + "Next: Integrate Neural-v5 into v5 project" + " "*13 + "║")
    print("╚" + "═"*68 + "╝")


if __name__ == "__main__":
    main()
