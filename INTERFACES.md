# Neural-v5 接口文档

**版本**: v1.0  
**更新**: 2026-02-11  
**状态**: ✅ **软件层连接完成**

---

## 一、连接状态总览

```
┌─────────────────────────────────────────────────────────────────────┐
│                        Neural-v5 软件连接图                          │
├─────────────────────────────────────────────────────────────────────┤
│                                                                     │
│   ┌─────────────────────┐                                           │
│   │   v5_posture_core   │◄── IMU传感器数据                         │
│   │   (姿态控制核心)     │                                           │
│   └──────────┬──────────┘                                           │
│              │                                                      │
│              │ v5_posture_get_fall_risk()                            │
│              │ v5_posture_get_balance_vector()                       │
│              │ v5_posture_get_consensus()                            │
│              │ v5_posture_get_imu_variance()                          │
│              │ v5_posture_get_consensus_divergence()                 │
│              ▼                                                      │
│   ┌─────────────────────┐                                           │
│   │ neural_v5_interface │◄── 软件连接完成 ✅                          │
│   │     (接口层)         │                                           │
│   └──────────┬──────────┘                                           │
│              │                                                      │
│              │ neural_v5_get_state()                                 │
│              │ neural_v5_infer()                                     │
│              │ neural_v5_update()                                     │
│              ▼                                                      │
│   ┌─────────────────────┐                                           │
│   │   v5_evo_sync        │───► 需要连接 ⚠️                           │
│   │   (进化同步核心)      │                                           │
│   └─────────────────────┘                                           │
│                                                                     │
└─────────────────────────────────────────────────────────────────────┘
```

---

## 二、已完成的连接 ✅

### 2.1 v5_posture_core → neural_v5_interface

| 函数 | 来源 | 状态 | 说明 |
|------|------|------|------|
| `v5_posture_get_imu_variance()` | v5_posture_core | ✅ 已连接 | 从balance_vector计算 |
| `v5_posture_get_consensus_divergence()` | v5_posture_core | ✅ 已连接 | 从consensus_state计算 |
| `v5_posture_get_fall_risk()` | v5_posture_core | ✅ 已连接 | 直接转发 |
| `v5_posture_get_balance_vector()` | v5_posture_core | ✅ 已连接 | 直接转发 |
| `v5_posture_get_consensus()` | v5_posture_core | ✅ 已连接 | 直接转发 |
| `v5_posture_get_state()` | v5_posture_core | ✅ 已连接 | 直接转发 |

### 2.2 数据流向

```
v5_posture_core                    neural_v5_interface
     │                                    │
     │ balance_vector_t                   │
     │ {                                   │
     │   fused_ax, fused_ay, fused_az       │
     │   angular_velocity_x/y              │
     │   tilt_x, tilt_y                    │
     │   balance_margin                   │
     │ }                                   │
     └────────────────────────────────────►┐
                                            │
                                            ▼ neural_v5_feature.c
                                    neural_state_t
                                    {
                                      .sensor_variance      // 计算
                                      .fall_risk_trend      // 直接
                                      .consensus_offset     // 计算
                                      .balance_margin       // 直接
                                    }
```

---

## 三、待完成的连接 ⚠️

### 3.1 v5_evo_sync ← neural_v5_interface

| 函数 | 目标 | 状态 | 说明 |
|------|------|------|------|
| `v5_evo_sync_set_params()` | v5_evo_sync | ⚠️ 存根 | 需要实现参数传递 |
| `v5_evo_sync_get_total_weight()` | v5_evo_sync | ✅ 已连接 | 从state读取 |
| `v5_evo_sync_get_convergence_score()` | v5_evo_sync | ✅ 已连接 | 直接调用 |

### 3.2 待实现功能

```
neural_v5_core.c                   v5_evo_sync
     │                                    │
     │ neural_control_t                    │
     │ {                                   │
     │   .lr_multiplier    ──────────────►│ 需要: set_lr_multiplier()
     │   .entropy_rate     ──────────────►│ 需要: set_entropy_rate()
     │ }                                   │
```

**需要的v5_evo_sync新接口**:
```c
// 建议在v5_evo_sync.h中添加:
void v5_evo_sync_set_lr_multiplier(float lr);     // 设置学习率
void v5_evo_sync_set_entropy_rate(float entropy); // 设置熵增率
```

---

## 四、软件层测试

### 4.1 测试模式

启用测试模式:
```c
#define NEURAL_V5_TEST_MODE
#include "neural_v5_interface.h"
```

### 4.2 测试场景

```c
// 平滑地面
neural_v5_interface_test_smooth_floor();

// 碎石地
neural_v5_interface_test_gravel();

// 传送带
neural_v5_interface_test_conveyor();

// 推力冲击
neural_v5_interface_test_impulse();
```

### 4.3 打印状态

```c
neural_v5_interface_print_status();

// 输出:
// [Neural-v5 Interface Status]
//   IMU Variance: 0.0100
//   Fall Risk: 0.0000
//   Consensus Div: 0.0000
//   Balance Margin: 0.8000
//   Convergence: 0.9800
```

---

## 五、使用方法

### 5.1 在真实硬件上使用

```c
#include "neural_v5.h"
#include "neural_v5_interface.h"

int main(void) {
    // 1. 初始化v5_posture_core
    v5_posture_core_init();
    
    // 2. 初始化neural_v5
    neural_v5_init();
    neural_v5_init_weights();
    
    // 3. 主循环
    while (1) {
        // 更新姿态数据
        v5_posture_core_tick();
        
        // Neural-v5推理
        neural_state_t state;
        neural_v5_get_state(&state);
        
        neural_control_t control;
        neural_v5_infer(&state, &control);
        
        // 应用控制参数到Evo-Sync
        v5_evo_sync_set_params(control.lr_multiplier, control.entropy_rate);
        
        // 定期进化
        if (should_update()) {
            float reward = neural_v5_calculate_reward();
            neural_v5_update(reward);
        }
    }
}
```

### 5.2 在仿真模式下使用

```c
#define NEURAL_V5_TEST_MODE
#include "neural_v5_interface.h"

int main(void) {
    neural_v5_init();
    neural_v5_init_weights();
    
    // 设置测试场景
    neural_v5_interface_test_conveyor();
    
    // 仿真运行
    while (1) {
        neural_state_t state;
        neural_v5_get_state(&state);  // 返回模拟数据
        neural_control_t control;
        neural_v5_infer(&state, &control);
    }
}
```

---

## 六、接口清单

### 6.1 从v5_posture_core获取

| 函数 | 返回类型 | 用途 |
|------|----------|------|
| `v5_posture_get_imu_variance()` | float | IMU方差 |
| `v5_posture_get_consensus_divergence()` | float | 共识分歧 |
| `v5_posture_get_fall_risk()` | fall_risk_t | 摔倒风险 |
| `v5_posture_get_balance_vector()` | balance_vector_t | 平衡向量 |
| `v5_posture_get_consensus()` | consensus_state_t | 共识状态 |
| `v5_posture_get_state()` | posture_state_t | 姿态状态 |

### 6.2 从v5_evo_sync获取

| 函数 | 返回类型 | 用途 |
|------|----------|------|
| `v5_evo_sync_get_total_weight()` | float | 信任权重 |
| `v5_evo_sync_get_convergence_score()` | float | 收敛分数 |
| `v5_evo_sync_set_params()` | void | 设置参数 |

### 6.3 HAL层

| 函数 | 返回类型 | 用途 |
|------|----------|------|
| `v5_hal_get_tick_ms()` | uint32_t | 毫秒计时 |
| `v5_hal_delay_ms()` | void | 毫秒延时 |

---

## 七、文件结构

```
neural_v5/
├── neural_v5_interface.h    ✅ 接口定义 (v1.0)
├── neural_v5_interface.c    ✅ 接口实现 (v1.0)
└── INTERFACES.md            ✅ 文档更新 (v1.0)
```

---

## 八、下一步

| 优先级 | 任务 | 说明 |
|--------|------|------|
| P0 | 完成v5_evo_sync_set_params() | 实现lr/entropy参数传递 |
| P1 | 添加单元测试 | 验证软件连接正确性 |
| P2 | 硬件层连接 | HAL层实现 |

---

**文档版本**: v1.0  
**最后更新**: 2026-02-11  
**连接状态**: ✅ **软件层已完成**
