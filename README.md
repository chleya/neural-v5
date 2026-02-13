# Neural-v5 项目结构

```
neural_v5/
├── NURAL_V5_ARCHITECTURE.md   # 架构设计文档 (本文档)
├── neural_v5.h                # 主头文件 (API定义)
├── neural_v5.c                # 主实现 (核心算法)
│
├── test/
│   ├── test_state.c           # 状态测试
│   ├── test_forward.c         # 前向传播测试
│   └── test_chaos.c           # 混沌测试
│
└── docs/
    └── FEATURE_SPEC.md        # 特征规范
```

## 文件依赖

```
neural_v5.h
    ↓
neural_v5.c
    ↓ (依赖外部)
    ├── v5_posture_core.h      # 获取传感器数据
    ├── v5_evo_sync.h          # 修改学习率
    └── v5_bayes_trust.h       # 修改熵增速度
```

## 编译方式

```bash
# 独立测试
gcc -DTEST_NEURAL_V5 -o test_neural_v5 neural_v5.c -lm

# 集成到v5项目
# 在v5项目中添加:
# - INCLUDE: neural_v5/
# - SOURCE: neural_v5/neural_v5.c
```

## 内存占用

| 组件 | 占用 |
|------|------|
| 权重矩阵 | 128 bytes |
| 状态变量 | ~64 bytes |
| 临时计算 | ~64 bytes |
| **总计** | **< 1KB** |

## API调用图

```
neural_v5_init()           // 初始化
    ↓
neural_v5_tick()           // 每周期调用
    ├── neural_v5_get_state()       // 获取特征
    ├── neural_v5_forward()         // 前向传播
    ├── neural_v5_apply_control()   // 应用控制
    └── neural_v5_update_weights()  // 定期更新
```

## 版本历史

| 版本 | 日期 | 说明 |
|------|------|------|
| v0.1 | 2026-02-11 | 初始设计 |
