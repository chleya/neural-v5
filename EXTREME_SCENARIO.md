# 极端场景推演: The Blackout & The Kick

## 场景定义

```
机器人在崎岖路面行走（λ 较高）
    ↓
突然遭遇猛烈撞击（外部剧烈扰动）
    ↓
总线松动，所有肢体节点（Node 1-N）瞬间掉线
```

## 时间线推演

### T+0ms: 撞击

```
IMU读数: ax, ay, az 爆表
λ: 从0.08 → 0.45 (瞬间突破阈值)
本能层: 平衡反射触发
共识层: 尝试发送PWM
```

### T+1ms: 断连

```
PWM发送: 无ACK响应
节点状态: 所有node_active[i] = 0
权重和: Σw_i = 0 (极端危险!)
```

### T+2ms: 灾难判定

```
λ_current = 0.45 (极高)
λ_max(Σw=0) = 0.015 × 0^0.72 = 0 (除零!)
```

### 危险: 除零错误

```c
// 危险代码!
float lambda_max = 0.015 * powf(weighted_sum, 0.72f);
// 如果 weighted_sum = 0: 结果 = NaN 或 0
```

### 解决方案: 安全查表

```c
// 安全版本
float v5_spcpb_lookup_safe(float weighted_sum)
{
    if (weighted_sum <= 0.0f)
        return 0.0f;  // 避免除零，返回0边界
    return v5_spcpb_lookup(weighted_sum);
}
```

### T+3ms: 最后一口气 (The Last Gasp)

```
判定: 致命去同步 (Fatal Desynchronization)
动作: EMERGENCY_SHUTDOWN
黑匣子: 保存状态到Flash/Backup SRAM
代谢: 强制降至 METABOLISM_SLEEP (168MHz)
```

## 伪代码

```c
void v5_spcpb_check(uint32_t now_ms)
{
    // 1. 计算加权和
    float weighted_sum = 0;
    for (int i = 0; i < NODE_COUNT; i++) {
        weighted_sum += g_state.node_active[i] * NODE_WEIGHT[i];
    }
    
    // 2. 安全查表 (防除零)
    float lambda_max = v5_spcpb_lookup_safe(weighted_sum);
    
    // 3. 获取当前λ
    float lambda_current = g_state.lambda;
    
    // 4. 灾难判定
    if (lambda_current > lambda_max * 1.5f) {
        // 超过安全边界50%
        p6_handle_degradation(FATAL_DESYNC);
    }
}

void p6_handle_degradation(p6_state_t new_state)
{
    switch (new_state) {
        case FATAL_DESYNC:
            // 立即紧急关机
            v5_metabolism_emergency_shutdown();
            
            // 保存黑匣子数据
            v5_blackbox_save(
                HAL_GetTick(),           // 时间戳
                g_state.lambda,          // 最终λ
                g_state.pitch,           // 最终姿态
                g_state.node_active,     // 节点状态
                FATAL_DESYNC             // 错误码
            );
            
            // 停止所有PWM
            v5_pwm_set(0, 0);
            
            // 进入最低功耗
            HAL_PWR_EnterSLEEPMode();
            break;
    }
}
```

## 黑匣子数据结构

```c
typedef struct {
    uint32_t timestamp;           // 时间戳
    uint32_t error_code;          // 错误码
    float lambda_current;         // 最终λ
    float lambda_max;            // 边界λ
    float pitch;                  // 最终姿态
    float roll;
    uint8_t node_active[8];       // 节点状态
    uint8_t mode;                  // 最终代谢模式
} blackbox_entry_t;
```

## 流程图

```
                    ┌─────────────────┐
                    │     T+0ms      │
                    │   撞击发生      │
                    └────────┬────────┘
                             │
                    ┌────────▼────────┐
                    │   λ 突破阈值    │
                    │  本能层触发    │
                    └────────┬────────┘
                             │
                    ┌────────▼────────┐
                    │   T+1ms       │
                    │  节点断连      │
                    │  Σw = 0       │
                    └────────┬────────┘
                             │
                    ┌────────▼────────┐
                    │   T+2ms       │
                    │  灾难判定      │
                    │  λ > λ_max    │
                    └────────┬────────┘
                             │
                    ┌────────▼────────┐
                    │   T+3ms       │
                    │  Last Gasp    │
                    │  黑匣子保存    │
                    │  紧急关机      │
                    └────────────────┘
```

## 测试用例

```c
void test_blackout_kick(void)
{
    printf("Testing Blackout & Kick... ");
    
    // 模拟: 高λ + 节点全掉线
    g_state.lambda = 0.45f;
    for (int i = 0; i < NODE_COUNT; i++) {
        g_state.node_active[i] = 0;
    }
    
    // 执行检查
    v5_spcpb_check(HAL_GetTick());
    
    // 验证: 应该触发FATAL_DESYNC
    assert(g_state.current_state == FATAL_DESYNC);
    
    // 验证: 应该保存黑匣子
    assert(g_blackbox.saved == 1);
    
    printf("PASSED!\n");
}
```

## 关键代码补丁

### 补丁1: SPCPB安全查表

```c
float v5_spcpb_lookup_safe(float weighted_sum)
{
    if (weighted_sum <= 0.0f) {
        return 0.0f;  // 避免除零
    }
    return v5_spcpb_lookup(weighted_sum);
}
```

### 补丁2: 紧急关机

```c
void v5_metabolism_emergency_shutdown(void)
{
    // 降至最低功耗
    v5_metabolism_set_mode(METABOLISM_SLEEP);
    
    // 记录
    g_stats.emergency_count++;
}
```

### 补丁3: 黑匣子保存

```c
void v5_blackbox_save(uint32_t time, uint32_t code, 
                     float lambda, float pitch, uint8_t *nodes)
{
    // 写入Flash最后一个扇区
    // (实际实现需要Flash驱动)
}
```

## 验证清单

- [ ] λ边界检查 (λ > λ_max)
- [ ] 节点全掉线处理 (Σw = 0)
- [ ] 除零保护 (安全查表)
- [ ] 紧急关机 (Last Gasp)
- [ ] 黑匣子保存 (状态快照)

## 结论

> "你的代码必须包含一个'死前遗言'机制，否则你永远不知道它是怎么死的。"

通过SPCPB安全查表 + 紧急关机 + 黑匣子保存三重保护，确保极端场景下系统能够:
1. 不崩溃
2. 保存现场
3. 记录错误原因
