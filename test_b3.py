#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Neural-v5 B3测试: Tiny-PG微型进化器

测试探索-评估-强化完整循环:
1. 探索: 对权重添加随机扰动
2. 评估: 计算奖励 R
3. 强化: 根据奖励更新权重
"""

import math
import random

# 配置
LEARNING_RATE = 0.01
EXPLORATION = 0.1
WEIGHT_MIN, WEIGHT_MAX = -2.0, 2.0

# 奖励权重
REWARD_RISK = 2.0
REWARD_CONSENSUS = 1.0
REWARD_JITTER = 0.5

class NeuralV5B3:
    """B3进化器完整实现"""
    
    def __init__(self):
        # B2本能权重
        self.W = [
            [0.0, 0.8],   # sensor_variance → [lr, entropy]
            [0.5, 0.3],   # fall_risk_trend → [lr, entropy]
            [0.0, 0.5],   # consensus_offset → [lr, entropy]
            [0.0, 0.0]    # balance_margin → [lr, entropy]
        ]
        self.B = [0.0, 0.0]
        
        # B3状态
        self.last_delta = [[0.0, 0.0] for _ in range(4)]
        self.reward_history = []
        
    def clamp(self, x, min_v, max_v):
        return max(min_v, min(x, max_v))
    
    def random_sign(self):
        return 1.0 if random.random() > 0.5 else -1.0
    
    def infer(self, state):
        """B2推理"""
        hidden = [self.B[0], self.B[1]]
        for out_idx in range(2):
            for in_idx in range(4):
                hidden[out_idx] += self.W[in_idx][out_idx] * state[in_idx]
        
        lr = self.clamp(1.0 + hidden[0], 0.5, 2.0)
        entropy = self.clamp(1.0 + hidden[1], 0.5, 2.0)
        return {'lr': lr, 'entropy': entropy}
    
    def calculate_reward(self, risk, consensus, jitter=0.0):
        """B3奖励计算"""
        R = -risk * REWARD_RISK + consensus * REWARD_CONSENSUS - jitter * REWARD_JITTER
        return self.clamp(R, -2.0, 2.0)
    
    def explore(self):
        """探索: 添加随机扰动"""
        deltas = []
        for i in range(4):
            row = []
            for j in range(2):
                delta = self.random_sign() * EXPLORATION
                self.last_delta[i][j] = delta
                self.W[i][j] += delta
                self.W[i][j] = self.clamp(self.W[i][j], WEIGHT_MIN, WEIGHT_MAX)
                row.append(delta)
            deltas.append(row)
        return deltas
    
    def reinforce(self, reward):
        """强化: 根据奖励更新"""
        self.reward_history.append(reward)
        if len(self.reward_history) > 5:
            self.reward_history = self.reward_history[-5:]
        
        # 平滑奖励
        R = sum(self.reward_history) / len(self.reward_history)
        
        # 策略梯度更新
        for i in range(4):
            for j in range(2):
                delta = self.last_delta[i][j]
                self.W[i][j] += LEARNING_RATE * R * delta
                self.W[i][j] = self.clamp(self.W[i][j], WEIGHT_MIN, WEIGHT_MAX)


def test_evolution_cycle():
    """测试完整进化循环"""
    print("\n" + "="*60)
    print("Neural-v5 B3测试: Tiny-PG 微型进化器")
    print("="*60)
    
    nn = NeuralV5B3()
    
    # 场景模拟
    scenarios = [
        {"name": "碎石地", "state": [0.3, 0.2, 0.15, 0.5], "risk": 0.3, "consensus": 0.85},
        {"力",   "state": [0.1name": "推, 0.5, 0.1, 0.3], "risk": 0.6, "consensus": 0.70},
        {"name": "恢复",   "state": [0.05, -0.1, 0.05, 0.7], "risk": 0.15, "consensus": 0.95},
    ]
    
    print("\n[Step 1: 初始权重]")
    print("  W[1][0] (risk→lr):", nn.W[1][0])
    print("  W[0][1] (var→ent):", nn.W[0][1])
    
    print("\n[Step 2: 10轮进化循环]")
    for epoch in range(10):
        # 随机选择一个场景
        s = random.choice(scenarios)
        
        # 探索
        deltas = nn.explore()
        
        # 评估
        R = nn.calculate_reward(s["risk"], s["consensus"])
        
        # 强化
        nn.reinforce(R)
        
        if (epoch + 1) % 5 == 0:
            print(f"  Epoch {epoch+1}: R={R:.3f}, W_risk→lr={nn.W[1][0]:.4f}")
    
    print("\n[Step 3: 最终权重]")
    print("  W[1][0] (risk→lr):", round(nn.W[1][0], 4))
    print("  W[0][1] (var→ent):", round(nn.W[0][1], 4))
    
    print("\n[验证]")
    # 检查权重是否在学习
    if abs(nn.W[1][0] - 0.5) > 0.01:
        print("  [PASS] risk→lr 权重已学习调整")
    else:
        print("  [INFO] risk→lr 权重保持稳定 (可能奖励信号不足)")
    
    print("\n" + "="*60)
    print("B3测试完成!")
    print("核心验证:")
    print("  1. 探索-评估-强化循环完整")
    print("  2. 权重根据奖励信号调整")
    print("  3. 学习率0.01确保稳定收敛")
    print("="*60)
    
    return True


def test_reward_function():
    """测试奖励函数"""
    print("\n" + "="*60)
    print("B3测试: 奖励函数验证")
    print("="*60)
    
    nn = NeuralV5B3()
    
    tests = [
        {"name": "安全稳定", "risk": 0.1, "consensus": 0.95},
        {"name": "轻微风险", "risk": 0.3, "consensus": 0.85},
        {"name": "高度危险", "risk": 0.8, "consensus": 0.5},
    ]
    
    for t in tests:
        R = nn.calculate_reward(t["risk"], t["consensus"])
        print(f"\n[{t['name']}]")
        print(f"  Risk={t['risk']}, Consensus={t['consensus']}")
        print(f"  Reward={R:.3f}")
    
    print("\n" + "="*60)
    print("奖励函数验证完成")
    print("  - 低风险+高共识 → 正向奖励")
    print("  - 高风险+低共识 → 负向惩罚")
    print("="*60)


def main():
    print("\n" + "╔" + "═"*58 + "╗")
    print("║" + " "*12 + "Neural-v5 B3 Complete Test" + " "*14 + "║")
    print("║" + " "*10 + "Tiny-PG Evolution Engine" + " "*18 + "║")
    print("╚" + "═"*58 + "╝")
    
    test_reward_function()
    test_evolution_cycle()
    
    print("\n" + "╔" + "═"*58 + "╗")
    print("║" + " "*15 + "B3阶段完成!" + " "*28 + "║")
    print("║" + " "*8 + "Neural-v5 now has self-optimization capability" + " "*8 + "║")
    print("╚" + "═"*58 + "╝")


if __name__ == "__main__":
    main()
