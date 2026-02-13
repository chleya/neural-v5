#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Neural-v5 B2测试: L1推理层验证

测试碎石地场景:
- 输入: sensor_variance=0.3, fall_risk_trend=0.2, consensus_offset=0.15, balance_margin=0.5
- 预期输出: lr_multiplier > 1.0, entropy_rate > 1.0
"""

import math

# 配置
NEURAL_W = [
    [0.0, 0.8],   # sensor_variance → [lr, entropy]
    [0.5, 0.3],   # fall_risk_trend → [lr, entropy]
    [0.0, 0.5],   # consensus_offset → [lr, entropy]
    [0.0, 0.0]    # balance_margin → [lr, entropy]
]

NEURAL_B = [0.0, 0.0]  # 偏置

def clamp(x, min_v, max_v):
    return max(min_v, min(x, max_v))

def infer(state):
    """L1推理"""
    hidden = [0.0, 0.0]
    
    for out_idx in range(2):
        s = NEURAL_B[out_idx]
        for in_idx in range(4):
            s += NEURAL_W[in_idx][out_idx] * state[in_idx]
        hidden[out_idx] = s
    
    lr = clamp(1.0 + hidden[0], 0.5, 2.0)
    entropy = clamp(1.0 + hidden[1], 0.5, 2.0)
    
    return {'lr': lr, 'entropy': entropy}

def test_scenario_gravel():
    """碎石地场景测试"""
    print("\n" + "="*60)
    print("B2测试: 碎石地场景推理验证")
    print("="*60)
    
    # 碎石地状态
    state = {
        'sensor_variance': 0.3,
        'fall_risk_trend': 0.2,
        'consensus_offset': 0.15,
        'balance_margin': 0.5
    }
    
    print("\n[输入状态 - 碎石地]")
    print(f"  sensor_variance:  {state['sensor_variance']}")
    print(f"  fall_risk_trend:  {state['fall_risk_trend']}")
    print(f"  consensus_offset: {state['consensus_offset']}")
    print(f"  balance_margin:   {state['balance_margin']}")
    
    # 推理
    state_vec = [state['sensor_variance'], state['fall_risk_trend'], 
                 state['consensus_offset'], state['balance_margin']]
    control = infer(state_vec)
    
    print("\n[输出控制]")
    print(f"  lr_multiplier: {control['lr']:.4f} (预期: >1.0)")
    print(f"  entropy_rate:  {control['entropy']:.4f} (预期: >1.0)")
    
    # 验证
    print("\n[验证]")
    passed = True
    
    if control['lr'] > 1.0:
        print("  [PASS] lr_multiplier > 1.0: 学习率增强")
    else:
        print("  [FAIL] lr_multiplier <= 1.0: 学习率未增强")
        passed = False
    
    if control['entropy'] > 1.0:
        print("  [PASS] entropy_rate > 1.0: 熵增加快")
    else:
        print("  [FAIL] entropy_rate <= 1.0: 熵增未加快")
        passed = False
    
    return passed

def test_scenario_smooth():
    """平滑地板测试 (应该是中性)"""
    print("\n" + "="*60)
    print("B2测试: 平滑地板场景 (中性验证)")
    print("="*60)
    
    state = [0.0, 0.0, 0.0, 0.8]
    control = infer(state)
    
    print("\n[输入状态 - 平滑地板]")
    print(f"  全零状态 (除balance_margin=0.8)")
    
    print("\n[输出控制]")
    print(f"  lr_multiplier: {control['lr']:.4f} (预期: ~1.0)")
    print(f"  entropy_rate:  {control['entropy']:.4f} (预期: ~1.0)")
    
    print("\n[验证]")
    passed = True
    
    if 0.99 <= control['lr'] <= 1.01:
        print("  [PASS] lr_multiplier ≈ 1.0: 中性状态")
    else:
        print("  [FAIL] lr_multiplier 偏离1.0")
        passed = False
    
    if 0.99 <= control['entropy'] <= 1.01:
        print("  [PASS] entropy_rate ≈ 1.0: 中性状态")
    else:
        print("  [FAIL] entropy_rate 偏离1.0")
        passed = False
    
    return passed

def test_scenario_disturbance():
    """推力场景测试"""
    print("\n" + "="*60)
    print("B2测试: 侧向推力场景")
    print("="*60)
    
    state = [0.1, 0.5, 0.1, 0.3]  # 高风险状态
    control = infer(state)
    
    print("\n[输入状态 - 推力]")
    print(f"  fall_risk_trend: 0.5 (高风险)")
    print(f"  balance_margin:  0.3 (低余量)")
    
    print("\n[输出控制]")
    print(f"  lr_multiplier: {control['lr']:.4f}")
    print(f"  entropy_rate:  {control['entropy']:.4f}")
    
    return control['lr'] > 1.2

def main():
    print("\n" + "╔" + "═"*58 + "╗")
    print("║" + " "*15 + "Neural-v5 B2测试" + " "*21 + "║")
    print("║" + " "*12 + "L1推理层验证" + " "*25 + "║")
    print("╚" + "═"*58 + "╝")
    
    results = []
    
    results.append(("平滑地板", test_scenario_smooth()))
    results.append(("碎石地", test_scenario_gravel()))
    results.append(("推力", test_scenario_disturbance()))
    
    print("\n" + "="*60)
    print("B2测试总结")
    print("="*60)
    
    for name, passed in results:
        status = "[PASS]" if passed else "[FAIL]"
        print(f"  {name:12s}: {status}")
    
    all_passed = all(p for _, p in results)
    
    print("\n" + "="*60)
    if all_passed:
        print("B2测试全部通过!")
        print("\n核心验证:")
        print("  1. 平滑地板: 输出≈1.0 (与v1.0行为一致)")
        print("  2. 碎石地: lr>1.0且entropy>1.0 (本能响应)")
        print("  3. 推力: 高风险时增强控制")
        print("\n建议: 进入B3阶段，实现权重自进化。")
    else:
        print("B2测试失败，请检查。")
    print("="*60)
    
    return 0 if all_passed else 1

if __name__ == "__main__":
    main()
