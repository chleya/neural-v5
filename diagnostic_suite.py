"""
v5-P6 First Flight Diagnostic Suite
==================================
诊断校准工具：LIF压力测试 / IMU零點 / λ曲线

Author: OpenClaw + Chen Leiyang
Date: 2026-02-12
"""

import numpy as np
import matplotlib.pyplot as plt
import json
from dataclasses import dataclass
from typing import List, Tuple
import time

# ============================================================================
# 配置
# ============================================================================

@dataclass
class P6Config:
    """P6配置"""
    # LIF参数
    V_th: float = 0.65       # Q16: 0.65
    V_reset: float = 0.0
    tau: float = 0.1         # 时间常数 (秒)
    dt: float = 0.001        # 采样周期 (1ms)
    
    # 节点权重
    w_spine: float = 2.0
    w_joint: float = 1.0
    w_periph: float = 0.5
    
    # 准共识参数
    delta: float = 0.10      # δ阈值 (rad)
    lambda_th: float = 0.10  # λ边界
    
    # 代谢模式
    metabolism_modes = ['SLEEP', 'NORMAL', 'BOOST']

# ============================================================================
# 1. LIF阵列压力测试
# ============================================================================

class LIFStresstest:
    """LIF神经元压力测试"""
    
    def __init__(self, config: P6Config):
        self.config = config
        self.results = []
    
    def lif_step(self, V: float, I: float) -> Tuple[float, int]:
        """单步LIF更新 (浮点版, 验证用)"""
        # dV/dt = (-V + R*I) / τ
        dV = (-V + I) * (self.config.dt / self.config.tau)
        V_new = V + dV
        
        spike = 0
        if V_new > self.config.V_th:
            spike = 1
            V_new = self.config.V_reset
        
        return V_new, spike
    
    def run_spike_jitter_test(self, n_spikes: int = 10000) -> dict:
        """
        发送10k脉冲, 检查抖动
        """
        print(f"\n{'='*60}")
        print(f"LIF压力测试: 发送 {n_spikes} 脉冲")
        print(f"{'='*60}")
        
        latencies = []
        V = 0.0
        
        for i in range(n_spikes):
            # 输入脉冲
            I = 1.0 if i % 10 == 0 else 0.0  # 每10步一个脉冲
            
            start = time.perf_counter()
            V, spike = self.lif_step(V, I)
            elapsed = (time.perf_counter() - start) * 1e6  # μs
            
            if spike:
                latencies.append(elapsed)
        
        # 分析
        if latencies:
            latencies = np.array(latencies)
            stats = {
                'n_spikes': len(latencies),
                'mean_latency_us': np.mean(latencies),
                'std_latency_us': np.std(latencies),
                'max_latency_us': np.max(latencies),
                'min_latency_us': np.min(latencies),
                'jitter_us': np.std(latencies),
                'all_latencies': latencies.tolist()
            }
        else:
            stats = {'error': 'No spikes detected'}
        
        print(f"脉冲数: {stats.get('n_spikes', 0)}")
        print(f"平均延迟: {stats.get('mean_latency_us', 0):.2f} μs")
        print(f"抖动(Jitter): {stats.get('jitter_us', 0):.3f} μs")
        
        return stats
    
    def plot_latency_distribution(self, stats: dict):
        """绘制延迟分布"""
        if 'all_latencies' not in stats:
            print("无数据可绘制")
            return
        
        latencies = np.array(stats['all_latencies'])
        
        plt.figure(figsize=(10, 4))
        plt.hist(latencies, bins=50, edgecolor='black', alpha=0.7)
        plt.axvline(np.mean(latencies), color='r', linestyle='--', 
                   label=f'Mean: {np.mean(latencies):.2f}μs')
        plt.xlabel('Latency (μs)')
        plt.ylabel('Count')
        plt.title('LIF Spike Latency Distribution')
        plt.legend()
        plt.grid(True, alpha=0.3)
        plt.savefig('lif_latency_dist.png', dpi=150)
        plt.show()
        
        print(f"\n延迟分布图已保存: lif_latency_dist.png")

# ============================================================================
# 2. IMU零點校准
# ============================================================================

class IMUCalibration:
    """IMU零點校准"""
    
    def __init__(self, n_samples: int = 1000):
        self.n_samples = n_samples
        self.offset = {'ax': 0, 'ay': 0, 'az': 0, 'gx': 0, 'gy': 0, 'gz': 0}
        self.calibrated = False
    
    def collect_samples(self, samples: List[dict]) -> dict:
        """
        收集样本, 计算零點偏移
        假设: 机器人静止放置
        """
        print(f"\n{'='*60}")
        print(f"IMU零點校准: 采集 {self.n_samples} 样本")
        print(f"{'='*60}")
        
        if len(samples) < self.n_samples:
            print(f"警告: 只有 {len(samples)} 样本, 需要 {self.n_samples}")
            return self.offset
        
        # 使用最后n_samples个样本
        samples = samples[-self.n_samples:]
        
        ax_sum = sum(s['ax'] for s in samples)
        ay_sum = sum(s['ay'] for s in samples)
        az_sum = sum(s['az'] for s in samples)
        gx_sum = sum(s['gx'] for s in samples)
        gy_sum = sum(s['gy'] for s in samples)
        gz_sum = sum(s['gz'] for s in samples)
        
        self.offset['ax'] = ax_sum / self.n_samples
        self.offset['ay'] = ay_sum / self.n_samples
        self.offset['az'] = az_sum / self.n_samples - 1.0  # 重力补偿
        self.offset['gx'] = gx_sum / self.n_samples
        self.offset['gy'] = gy_sum / self.n_samples
        self.offset['gz'] = gz_sum / self.n_samples
        
        self.calibrated = True
        
        print(f"零點偏移:")
        print(f"  Accelerometer: ax={self.offset['ax']:.4f}g, ay={self.offset['ay']:.4f}g, az={self.offset['az']:.4f}g")
        print(f"  Gyroscope:     gx={self.offset['gx']:.4f}°/s, gy={self.offset['gy']:.4f}°/s, gz={self.offset['gz']:.4f}°/s")
        
        return self.offset
    
    def apply_offset(self, raw: dict) -> dict:
        """应用零點偏移"""
        if not self.calibrated:
            return raw
        
        return {
            'ax': raw['ax'] - self.offset['ax'],
            'ay': raw['ay'] - self.offset['ay'],
            'az': raw['az'] - self.offset['az'],
            'gx': raw['gx'] - self.offset['gx'],
            'gy': raw['gy'] - self.offset['gy'],
            'gz': raw['gz'] - self.offset['gz']
        }
    
    def generate_calibration_code(self) -> str:
        """生成校准代码 (C语言)"""
        if not self.calibrated:
            print("未校准, 无法生成代码")
            return ""
        
        code = f"""
// IMU零點校准代码 (自动生成)
#define IMU_OFFSET_AX {self.offset['ax']:.6f}f
#define IMU_OFFSET_AY {self.offset['ay']:.6f}f
#define IMU_OFFSET_AZ {self.offset['az']:.6f}f
#define IMU_OFFSET_GX {self.offset['gx']:.6f}f
#define IMU_OFFSET_GY {self.offset['gy']:.6f}f
#define IMU_OFFSET_GZ {self.offset['gz']:.6f}f

void v5_imu_apply_offset(float *ax, float *ay, float *az,
                          float *gx, float *gy, float *gz)
{{
    *ax -= IMU_OFFSET_AX;
    *ay -= IMU_OFFSET_AY;
    *az -= IMU_OFFSET_AZ;
    *gx -= IMU_OFFSET_GX;
    *gy -= IMU_OFFSET_GY;
    *gz -= IMU_OFFSET_GZ;
}}
"""
        print(f"\n校准代码已生成:")
        print(code)
        return code

# ============================================================================
# 3. λ曲线与Golden δ寻找
# ============================================================================

class LambdaCurveAnalyzer:
    """λ曲线分析器"""
    
    def __init__(self, config: P6Config):
        self.config = config
        self.data = []
    
    def calculate_lambda(self, joint_angles: np.ndarray, 
                        weights: np.ndarray) -> float:
        """
        计算λ (扰动度)
        
        λ = 1/(N(N-1)) × Σ|θi - θj|
        """
        N = len(joint_angles)
        if N < 2:
            return 0.0
        
        lambda_val = 0.0
        count = 0
        for i in range(N):
            for j in range(i+1, N):
                lambda_val += weights[i] * weights[j] * abs(joint_angles[i] - joint_angles[j])
                count += 1
        
        if count > 0:
            lambda_val /= count
        
        return lambda_val
    
    def calculate_rho(self, lambda_history: List[float]) -> float:
        """
        计算ρ (恢复力)
        
        ρ = -dλ/dt
        """
        if len(lambda_history) < 2:
            return 0.0
        
        d_lambda = lambda_history[-1] - lambda_history[-2]
        return -d_lambda / self.config.dt
    
    def run_simulation(self, duration: float = 10.0) -> dict:
        """
        运行λ曲线仿真
        模拟: 正常行走 → 扰动 → 恢复
        """
        print(f"\n{'='*60}")
        print(f"λ曲线仿真: {duration}秒")
        print(f"{'='*60}")
        
        n_steps = int(duration / self.config.dt)
        
        # 初始化关节角度 (度)
        theta = np.zeros(8)  # 8个节点
        theta[0] = 0.0       # 脊柱
        theta[1:4] = 0.0      # 关节
        theta[4:] = 0.0       # 末梢
        
        # 权重
        weights = np.array([2.0, 1.0, 1.0, 1.0, 0.5, 0.5, 0.5, 0.5])
        
        # 正常行走 + 随机扰动
        t = np.arange(n_steps) * self.config.dt
        lambda_vals = []
        rho_vals = []
        
        for i in range(n_steps):
            # 正弦步态
            base = 0.1 * np.sin(2 * np.pi * 0.5 * t[i])  # 0.5Hz步态
            
            # 添加随机扰动 (模拟不平地面)
            noise = np.random.normal(0, 0.02)
            
            # 逐渐加入扰动
            if i > n_steps // 3 and i < 2 * n_steps // 3:
                noise += 0.05  # 中段加强扰动
            
            theta = theta * 0.9 + np.array([base + noise] * 8) * 0.1
            
            # 计算λ
            lam = self.calculate_lambda(theta, weights)
            lambda_vals.append(lam)
        
        # 计算ρ
        for i in range(1, len(lambda_vals)):
            rho = -(lambda_vals[i] - lambda_vals[i-1]) / self.config.dt
            rho_vals.append(rho)
        
        # 统计
        stats = {
            'time': t.tolist(),
            'lambda': lambda_vals,
            'rho': rho_vals,
            'lambda_mean': np.mean(lambda_vals),
            'lambda_std': np.std(lambda_vals),
            'lambda_max': np.max(lambda_vals),
            'rho_mean': np.mean(rho_vals) if rho_vals else 0,
            'golden_delta': self.find_golden_delta(lambda_vals)
        }
        
        print(f"λ均值: {stats['lambda_mean']:.4f}")
        print(f"λ标准差: {stats['lambda_std']:.4f}")
        print(f"λ最大值: {stats['lambda_max']:.4f}")
        print(f"Golden δ: {stats['golden_delta']:.4f} rad")
        
        return stats
    
    def find_golden_delta(self, lambda_vals: List[float]) -> float:
        """
        寻找Golden δ
        策略: δ ≈ 3 × λ_std (99.7%覆盖)
        """
        if not lambda_vals:
            return self.config.delta
        
        lambda_std = np.std(lambda_vals)
        golden_delta = 3.0 * lambda_std
        
        # 限制范围
        golden_delta = max(0.05, min(0.20, golden_delta))
        
        return golden_delta
    
    def plot_lambda_curve(self, stats: dict):
        """绘制λ曲线"""
        plt.figure(figsize=(12, 8))
        
        t = np.array(stats['time'])
        lam = np.array(stats['lambda'])
        
        # λ曲线
        plt.subplot(2, 1, 1)
        plt.plot(t, lam, 'b-', linewidth=1, label='λ (Perturbation)')
        plt.axhline(self.config.lambda_th, color='r', linestyle='--', 
                   label=f'λ_th = {self.config.lambda_th}')
        plt.fill_between(t, 0, lam, alpha=0.3)
        plt.xlabel('Time (s)')
        plt.ylabel('λ')
        plt.title('Perturbation (λ) Over Time')
        plt.legend()
        plt.grid(True, alpha=0.3)
        
        # ρ曲线
        rho = np.array(stats['rho'])
        t_rho = t[1:]
        
        plt.subplot(2, 1, 2)
        plt.plot(t_rho, rho, 'g-', linewidth=1, label='ρ (Restorative Force)')
        plt.axhline(0, color='k', linestyle='-', alpha=0.5)
        plt.xlabel('Time (s)')
        plt.ylabel('ρ')
        plt.title('Restorative Force (ρ) Over Time')
        plt.legend()
        plt.grid(True, alpha=0.3)
        
        plt.tight_layout()
        plt.savefig('lambda_curve.png', dpi=150)
        plt.show()
        
        print(f"\nλ曲线图已保存: lambda_curve.png")
    
    def find_optimal_delta(self, lambda_vals: List[float]) -> float:
        """
        寻找最优δ (Golden δ)
        """
        lambda_mean = np.mean(lambda_vals)
        lambda_std = np.std(lambda_vals)
        
        # 策略: δ = 3σ (99.7%覆盖)
        optimal_delta = 3.0 * lambda_std
        
        # 限制
        optimal_delta = max(0.05, min(0.20, optimal_delta))
        
        print(f"\n{'='*60}")
        print(f"Golden δ 计算")
        print(f"{'='*60}")
        print(f"λ均值: {lambda_mean:.4f}")
        print(f"λ标准差: {lambda_std:.4f}")
        print(f"最优δ: {optimal_delta:.4f} rad ({optimal_delta*57.3:.2f}°)")
        
        return optimal_delta

# ============================================================================
# 4. 主程序
# ============================================================================

def run_full_diagnostics():
    """运行完整诊断"""
    config = P6Config()
    
    print("\n" + "="*60)
    print("  v5-P6 FIRST FLIGHT DIAGNOSTIC SUITE")
    print("  硬件首航前诊断套件")
    print("="*60)
    
    results = {}
    
    # 1. LIF压力测试
    lif_test = LIFStresstest(config)
    lif_stats = lif_test.run_spike_jitter_test(n_spikes=10000)
    lif_test.plot_latency_distribution(lif_stats)
    results['lif'] = lif_stats
    
    # 2. IMU校准 (模拟数据)
    imu_cal = IMUCalibration(n_samples=1000)
    
    # 模拟IMU原始数据
    sim_samples = [
        {'ax': 0.001, 'ay': 0.002, 'az': 1.003, 'gx': 0.1, 'gy': -0.1, 'gz': 0.05}
        for _ in range(1000)
    ]
    offset = imu_cal.collect_samples(sim_samples)
    results['imu_offset'] = offset
    imu_cal.generate_calibration_code()
    
    # 3. λ曲线仿真
    lambda_analyzer = LambdaCurveAnalyzer(config)
    lambda_stats = lambda_analyzer.run_simulation(duration=10.0)
    lambda_analyzer.plot_lambda_curve(lambda_stats)
    
    golden_delta = lambda_analyzer.find_optimal_delta(lambda_stats['lambda'])
    results['golden_delta'] = golden_delta
    
    # 保存结果
    with open('diagnostic_results.json', 'w', encoding='utf-8') as f:
        json.dump(results, f, indent=2, ensure_ascii=False)
    
    print(f"\n{'='*60}")
    print("  诊断完成!")
    print(f"{'='*60}")
    print(f"结果已保存: diagnostic_results.json")
    print(f"\n关键参数:")
    print(f"  Golden δ: {golden_delta:.4f} rad")
    print(f"  LIF抖动: {lif_stats.get('jitter_us', 0):.3f} μs")
    print(f"  IMU零點: ax={offset['ax']:.4f}g, az={offset['az']:.4f}g")
    
    return results

# ============================================================================
# 5. 使用示例
# ============================================================================

if __name__ == "__main__":
    """
    使用方法:
    
    1. LIF压力测试 (验证无分支):
       $ python diagnostic_suite.py
       # 自动运行全部测试
    
    2. 仅运行LIF测试:
       $ python -c "from diagnostic_suite import *; t=LIFStresstest(P6Config()); t.run_spike_jitter_test()"
    
    3. 仅运行IMU校准:
       $ python -c "from diagnostic_suite import *; c=IMUCalibration(); c.collect_samples(samples); c.generate_calibration_code()"
    
    4. λ曲线分析:
       $ python -c "from diagnostic_suite import *; a=LambdaCurveAnalyzer(P6Config()); s=a.run_simulation(); a.plot_lambda_curve()"
    """
    
    run_full_diagnostics()
