#!/usr/bin/env python3
"""
neural_v5_feature_test.py - Neural-v5 特征提取测试 (B1阶段)

测试场景:
1. 平滑地板 (Normal) - 低方差, 稳定趋势
2. 碎石路面 (Stochastic Noise) - 中方差, 波动共识
3. 侧向推力 (Disturbance) - 风险激增, 余量锐减

验证:
- 归一化: log(1+x)/log(101) → 0~1
- 平滑: Alpha=0.8 低通滤波
- 单调性: 风险增加时fall_risk_trend线性上升
"""

import math
import sys

# ========== 配置 ==========
FEATURE_HISTORY_SIZE = 10
SMOOTH_ALPHA = 0.8

# ========== 模拟数据 ==========
class MockPostureCore:
    """模拟v5_posture_core数据"""
    
    def __init__(self):
        # 模拟IMU数据 (ax, ay, az)
        self.imu = [0.0, 0.0, 1.0]  # 静止: 1g重力
        self.fall_risk = 0.1
        self.consensus_conf = 1.0
        self.balance_margin = 0.8
        
        # 历史数据
        self.imu_history = []
        self.risk_history = []
    
    def get_balance_vector(self):
        return {
            'fused_ax': self.imu[0],
            'fused_ay': self.imu[1],
            'fused_az': self.imu[2],
            'balance_margin': self.balance_margin
        }
    
    def get_fall_risk(self):
        return {'current_risk': self.fall_risk}
    
    def get_consensus(self):
        return {'avg_confidence': self.consensus_conf, 'valid_sensors': 4}


# ========== 特征提取器 (Python实现) ==========
class NeuralFeatureExtractor:
    """Neural-v5 特征提取器"""
    
    def __init__(self):
        self.last_risk = 0.0
        self.imu_variance_history = [-1.0] * FEATURE_HISTORY_SIZE
        self.feature_history = []
        self.imu_variance_head = 0
        self.feature_head = 0
    
    def normalize_log(self, x):
        """对数归一化: log(1+x)/log(101) → 0~1"""
        if x <= 0:
            return 0.0
        return math.log(1 + x) / math.log(101)
    
    def clamp(self, x, min_val, max_val):
        if x < min_val: return min_val
        if x > max_val: return max_val
        return x
    
    def compute_imu_variance(self, posture):
        """计算IMU方差"""
        var_ax = (posture.imu[0] - 0.0) ** 2
        var_ay = (posture.imu[1] - 0.0) ** 2
        var_az = (posture.imu[2] - 1.0) ** 2  # 1g为静止
        return var_ax + var_ay + var_az
    
    def compute_consensus_divergence(self, posture):
        """计算共识偏移"""
        ideal_trust = 1.0
        actual_trust = posture.consensus_conf
        return abs(ideal_trust - actual_trust)
    
    def get_state(self, posture):
        """获取4维特征状态"""
        raw = {
            'sensor_variance': self.compute_imu_variance(posture),
            'fall_risk_trend': posture.fall_risk - self.last_risk,
            'consensus_offset': self.compute_consensus_divergence(posture),
            'balance_margin': posture.balance_margin
        }
        self.last_risk = posture.fall_risk
        
        # 归一化
        raw['sensor_variance'] = self.normalize_log(raw['sensor_variance'])
        raw['consensus_offset'] = self.clamp(raw['consensus_offset'], 0, 1)
        raw['fall_risk_trend'] = self.clamp(raw['fall_risk_trend'], -1, 1)
        
        # 平滑
        if self.feature_history:
            last = self.feature_history[-1]
            smoothed = {}
            for k in raw:
                smoothed[k] = SMOOTH_ALPHA * raw[k] + (1 - SMOOTH_ALPHA) * last[k]
            raw = smoothed
        
        self.feature_history.append(raw)
        return raw


# ========== 测试场景 ==========
def test_scenario_1_normal(posture, extractor):
    """场景1: 平滑地板"""
    print("\n" + "="*60)
    print("场景1: 平滑地板 (Smooth Floor)")
    print("="*60)
    
    # 模拟静止状态
    posture.imu = [0.0, 0.0, 1.0]  # 1g重力
    posture.fall_risk = 0.1
    posture.consensus_conf = 1.0
    posture.balance_margin = 0.8
    
    extractor.feature_history = []  # 重置
    
    print("\n模拟数据:")
    print(f"  IMU: [{posture.imu[0]:.3f}, {posture.imu[1]:.3f}, {posture.imu[2]:.3f}]")
    print(f"  Fall Risk: {posture.fall_risk:.3f}")
    print(f"  Consensus Conf: {posture.consensus_conf:.3f}")
    print(f"  Balance Margin: {posture.balance_margin:.3f}")
    
    # 运行10次采样
    results = []
    for i in range(10):
        state = extractor.get_state(posture)
        results.append(state)
    
    avg = {k: sum(d[k] for d in results)/len(results) for k in results[0]}
    
    print("\n特征输出 (平均):")
    print(f"  sensor_variance:  {avg['sensor_variance']:.4f} (预期: ~0)")
    print(f"  fall_risk_trend:  {avg['fall_risk_trend']:.4f} (预期: ~0)")
    print(f"  consensus_offset: {avg['consensus_offset']:.4f} (预期: <0.1)")
    print(f"  balance_margin:   {avg['balance_margin']:.4f} (预期: ~0.8)")
    
    # 验证
    passed = True
    if avg['sensor_variance'] > 0.1:
        print("  ❌ sensor_variance 过高")
        passed = False
    if abs(avg['fall_risk_trend']) > 0.05:
        print("  ❌ fall_risk_trend 不稳定")
        passed = False
    if avg['consensus_offset'] > 0.1:
        print("  ❌ consensus_offset 过高")
        passed = False
    
    return passed


def test_scenario_2_gravel(posture, extractor):
    """场景2: 碎石路面"""
    print("\n" + "="*60)
    print("场景2: 碎石路面 (Gravel Terrain)")
    print("="*60)
    
    # 模拟碎石地: 中等振动
    posture.imu = [0.1, 0.05, 1.05]
    posture.fall_risk = 0.3
    posture.consensus_conf = 0.85
    posture.balance_margin = 0.5
    
    extractor.feature_history = []
    
    print("\n模拟数据:")
    print(f"  IMU: [{posture.imu[0]:.3f}, {posture.imu[1]:.3f}, {posture.imu[2]:.3f}]")
    print(f"  Fall Risk: {posture.fall_risk:.3f}")
    print(f"  Consensus Conf: {posture.consensus_conf:.3f}")
    print(f"  Balance Margin: {posture.balance_margin:.3f}")
    
    results = []
    for i in range(10):
        state = extractor.get_state(posture)
        results.append(avg := {k: sum(d[k] for d in results[-5:] or results)/5 for k in state.keys()} if len(results) >= 5 else state)
    
    avg = {k: sum(d[k] for d in results)/len(results) for k in results[0]}
    
    print("\n特征输出 (平均):")
    print(f"  sensor_variance:  {avg['sensor_variance']:.4f} (预期: 0.1~0.3)")
    print(f"  fall_risk_trend:  {avg['fall_risk_trend']:.4f} (预期: 波动)")
    print(f"  consensus_offset: {avg['consensus_offset']:.4f} (预期: 0.1~0.2)")
    print(f"  balance_margin:   {avg['balance_margin']:.4f} (预期: ~0.5)")
    
    passed = True
    if not (0.1 < avg['sensor_variance'] < 0.4):
        print("  ❌ sensor_variance 范围异常")
        passed = False
    if not (0.1 < avg['consensus_offset'] < 0.3):
        print("  ❌ consensus_offset 范围异常")
        passed = False
    
    return passed


def test_scenario_3_disturbance(posture, extractor):
    """场景3: 侧向推力"""
    print("\n" + "="*60)
    print("场景3: 侧向推力 (Lateral Disturbance)")
    print("="*60)
    
    # 模拟正常 → 推力 → 恢复
    extractor.feature_history = []
    
    print("\n模拟过程: 正常 → 推力 → 恢复")
    
    # 正常状态
    posture.imu = [0.0, 0.0, 1.0]
    posture.fall_risk = 0.1
    posture.balance_margin = 0.8
    
    results = []
    for i in range(3):
        results.append(extractor.get_state(posture))
    
    # 推力瞬间
    posture.imu = [0.5, 0.2, 1.1]  # 侧向冲击
    posture.fall_risk = 0.6        # 风险激增
    posture.balance_margin = 0.2   # 余量锐减
    
    push_state = extractor.get_state(posture)
    results.append(push_state)
    
    # 恢复
    posture.imu = [0.1, 0.0, 1.0]
    posture.fall_risk = 0.4
    posture.balance_margin = 0.5
    
    for i in range(3):
        results.append(extractor.get_state(posture))
    
    print("\n关键帧特征:")
    print("  正常状态 (i=2):      ", end="")
    print(f"trend={results[2]['fall_risk_trend']:.3f}, margin={results[2]['balance_margin']:.3f}")
    
    print("  推力瞬间 (i=3):      ", end="")
    print(f"trend={push_state['fall_risk_trend']:.3f}, margin={push_state['balance_margin']:.3f}")
    
    print("  恢复中 (i=6):        ", end="")
    print(f"trend={results[6]['fall_risk_trend']:.3f}, margin={results[6]['balance_margin']:.3f}")
    
    # 验证
    passed = True
    if push_state['fall_risk_trend'] < 0.3:
        print("  ❌ fall_risk_trend 激增不足")
        passed = False
    if push_state['balance_margin'] > 0.4:
        print("  ❌ balance_margin 下降不足")
        passed = False
    
    return passed


def test_monotonicity(posture, extractor):
    """测试单调性: 风险增加时fall_risk_trend线性上升"""
    print("\n" + "="*60)
    print("测试: 单调性 (Monotonicity)")
    print("="*60)
    
    extractor.feature_history = []
    posture.imu = [0.0, 0.0, 1.0]
    
    print("\n模拟风险阶梯上升:")
    trends = []
    for risk in [0.1, 0.3, 0.5, 0.7, 0.9]:
        posture.fall_risk = risk
        state = extractor.get_state(posture)
        trends.append(state['fall_risk_trend'])
        print(f"  Risk={risk:.1f} → trend={state['fall_risk_trend']:.4f}")
    
    # 检查单调性
    is_increasing = all(trends[i] <= trends[i+1] for i in range(len(trends)-1))
    
    print("\n验证:")
    if is_increasing:
        print("  ✅ fall_risk_trend 随风险增加而单调上升")
    else:
        print("  ❌ fall_risk_trend 单调性异常")
    
    return is_increasing


def test_normalization(posture, extractor):
    """测试归一化: log(1+x)/log(101)"""
    print("\n" + "="*60)
    print("测试: 归一化 (Normalization)")
    print("="*60)
    
    print("\n测试方差范围:")
    variances = [0.0, 0.01, 0.1, 1.0, 10.0, 100.0, 1000.0]
    
    for var in variances:
        norm = extractor.normalize_log(var)
        bar = "█" * int(norm * 40)
        print(f"  var={var:8.2f} → norm={norm:.4f} {bar}")
    
    # 验证
    passed = True
    if extractor.normalize_log(0) > 0.01:
        print("  ❌ 零值归一化失败")
        passed = False
    if extractor.normalize_log(1000) < 0.9:
        print("  ❌ 大值归一化失败")
        passed = False
    
    if passed:
        print("  ✅ 归一化逻辑正确")
    
    return passed


def main():
    print("\n" + "╔" + "═"*58 + "╗")
    print("║" + " "*15 + "Neural-v5 特征提取测试" + " "*15 + "║")
    print("║" + " "*12 + "B1阶段: 特征空间验证" + " "*17 + "║")
    print("╚" + "═"*58 + "╝")
    
    posture = MockPostureCore()
    extractor = NeuralFeatureExtractor()
    
    results = []
    
    # 运行测试
    results.append(("平滑地板", test_scenario_1_normal(posture, extractor)))
    results.append(("碎石路面", test_scenario_2_gravel(posture, extractor)))
    results.append(("侧向推力", test_scenario_3_disturbance(posture, extractor)))
    results.append(("单调性", test_monotonicity(posture, extractor)))
    results.append(("归一化", test_normalization(posture, extractor)))
    
    # 总结
    print("\n" + "="*60)
    print("测试总结")
    print("="*60)
    
    for name, passed in results:
        status = "✅ PASS" if passed else "❌ FAIL"
        print(f"  {name:12s}: {status}")
    
    all_passed = all(p for _, p in results)
    
    print("\n" + "="*60)
    if all_passed:
        print("🎉 所有测试通过! B1特征提取质量验证完成。")
        print("\n特征指纹已形成:")
        print("  - 平滑地板: var→0, trend→0, cons→0, margin→1")
        print("  - 碎石地:   var↑, trend↔, cons↑, margin↓")
        print("  - 推力:     var↑, trend↑↑, margin↓↓")
        print("\n建议: 进入B2阶段，实现L1推理层。")
    else:
        print("⚠️  部分测试失败，请检查特征提取逻辑。")
    print("="*60)
    
    return 0 if all_passed else 1


if __name__ == "__main__":
    sys.exit(main())
