# v5-P6 MVP 快速使用指南

## 文件结构

```
neural_v5/
├── v5_p6_mvp.c/h      # P6主循环 (双层架构)
├── v5_lif_int.c/h     # LIF神经元 (整数优化)
├── v5_instinct.c/h    # 本能层 (平衡/跌倒保护)
├── v5_spcpb.h         # SPCPB边界检查
└── v5_metabolism.h    # 代谢DVFS映射
```

## 核心特性

| 特性 | 实现 |
|------|------|
| LIF滤波 | 纯整数运算, 无浮点 |
| 双层架构 | 本能层抢占共识层 |
| SPCPB边界 | λ_max = 0.015 × (∑w)^0.72 |
| 代谢DVFS | 频率切换替代浮点运算 |
| 降级策略 | NOMINAL/STRESSED/DEGRADED/REFLEX |

## 使用方法

```c
// 1. 初始化
v6_p6_init();

// 2. SysTick中断 (1ms)
void SysTick_Handler(void) {
    v6_p6_tick(HAL_GetTick());
    HAL_IncTick();
}

// 3. 主循环 (空闲任务)
while (1) {
    // 可处理日志、通信等低优先级任务
    HAL_Delay(1);
}
```

## 状态机

```
NOMINAL → STRESSED → DEGRADED → REFLEX
  正常     受压       降级       反射
(本能层接管)
```

## 调参

| 参数 | 值 | 说明 |
|------|-----|------|
| BALANCE_THRESHOLD | 0.3 rad | 平衡保持阈值 |
| FALL_THRESHOLD | 0.6 rad | 跌倒保护阈值 |
| DEADLINE_INSTINCT | 10 ms | 本能层硬时限 |
| DEADLINE_CONSENSUS | 100 ms | 共识层软时限 |

## 验证

```bash
# 编译
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16

# 测试
# 1. 观察状态机转移
# 2. 测量LIF延迟 (目标: <50μs)
# 3. 验证本能响应 (<10ms)
```
