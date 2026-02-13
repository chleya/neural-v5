# v5-P6 诊断套件使用指南

## 功能

| 测试 | 文件 | 目的 |
|------|------|------|
| LIF压力测试 | `diagnostic_suite.py` | 验证无分支, 测量抖动 |
| IMU零點校准 | `diagnostic_suite.py` | 生成零點偏移代码 |
| λ曲线分析 | `diagnostic_suite.py` | 寻找Golden δ |

## 使用方法

### 1. 完整诊断
```bash
cd neural_v5
python diagnostic_suite.py
```

### 2. 仅LIF测试
```python
from diagnostic_suite import *
lif = LIFStresstest(P6Config())
stats = lif.run_spike_jitter_test(10000)
lif.plot_latency_distribution(stats)
```

### 3. 仅IMU校准
```python
# 采集真实数据后
samples = [{'ax': ..., 'ay': ..., ...}, ...]
cal = IMUCalibration(1000)
cal.collect_samples(samples)
cal.generate_calibration_code()
```

### 4. λ曲线分析
```python
analyzer = LambdaCurveAnalyzer(P6Config())
stats = analyzer.run_simulation(duration=10.0)
analyzer.plot_lambda_curve(stats)
golden_delta = analyzer.find_optimal_delta(stats['lambda'])
```

## 关键参数解读

### δ (Golden Delta)
- **定义**: 准共识阈值
- **公式**: δ ≈ 3 × λ_std
- **范围**: 0.05 ~ 0.20 rad
- **建议**: 首航时从0.15开始, 根据表现调整

### λ (Perturbation)
- **定义**: 系统扰动度
- **计算**: λ = 平均关节角度差
- **目标**: λ < 0.10

### ρ (Restorative Force)
- **定义**: 恢复力 = -dλ/dt
- **目标**: ρ > 0 (主动恢复)

## 输出文件

| 文件 | 内容 |
|------|------|
| `lif_latency_dist.png` | LIF延迟分布图 |
| `lambda_curve.png` | λ/ρ时间曲线 |
| `diagnostic_results.json` | 完整诊断结果 |

## 首航检查表

- [ ] LIF抖动 < 1μs
- [ ] IMU零點已校准
- [ ] Golden δ已确定
- [ ] λ_max < λ_th
- [ ] ρ > 0 (主动恢复)

## 注意事项

1. **接地**: 高速代谢时检查共地
2. **散热**: BOOST模式注意温度
3. **δ调节**: 允许"sloppy", 逐步收紧
