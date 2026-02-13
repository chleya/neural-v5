# v5-Embodied Panic Recovery - 崩溃恢复协议

**版本**: v1.0  
**日期**: 2026-02-11

---

## 一、紧急程度分级

| 等级 | 名称 | 颜色 | 含义 |
|------|------|------|------|
| 0 | GREEN | 绿色 | 正常 |
| 1 | YELLOW | 黄色 | 警告 |
| 2 | ORANGE | 橙色 | 危险 |
| 3 | RED | 红色 | 危机 |

---

## 二、故障检测

### 2.1 IMU掉线检测

```c
if (HAL_GetTick() - last_imu_time > 1000ms) {
    imu_missing = true;
}
```

### 2.2 舵机过流检测

```c
if (current_ma > 800mA) {
    stall_start = HAL_GetTick();
    if (HAL_GetTick() - stall_start > 500ms) {
        servo_overcurrent = true;
        v5_actuator_stop_all();
    }
}
```

### 2.3 温度检测

```c
if (cpu_temp > 70℃) cpu_overheat = true;
if (servo_temp > 60℃) servo_overheat = true;
```

### 2.4 电压检测

```c
if (voltage < 3.0V) low_voltage = true;
```

---

## 三、假死状态 (Coma Mode)

### 进入条件

- IMU掉线
- 舵机堵转
- 看门狗超时

### 行为

```c
void enter_coma_state(void) {
    in_coma = true;
    v5_actuator_stop_all();  // 停止所有PWM
    dashboard_trigger("PANIC: COMA MODE");
}
```

---

## 四、通信协议

### PANIC包 (TYPE=0x06)

```
[HEAD=0xAA] [TYPE=0x06] [PAYLOAD] [CHECKSUM]

PAYLOAD (17 bytes):
  [0] level           - 紧急等级
  [1] flags           - 故障标志位
  [2-5] cpu_temp      - CPU温度
  [6-9] servo_temp    - 舵机温度
  [10-13] voltage     - 系统电压
  [14-17] panic_count - 紧急事件次数
```

### 故障标志位

| 位 | 标志 | 含义 |
|----|------|------|
| 0 | in_coma | 假死状态 |
| 1 | imu_missing | IMU掉线 |
| 2 | servo_overcurrent | 舵机过流 |
| 3 | cpu_overheat | CPU过热 |
| 4 | servo_overheat | 舵机过热 |
| 5 | low_voltage | 低电压 |
| 6 | watchdog_expired | 看门狗超时 |
| 7 | manual_stop | 手动急停 |

---

## 五、使用示例

### STM32端

```c
#include "v5_panic_recovery.h"

int main(void) {
    v5_panic_init();
    
    while (1) {
        uint32_t now = HAL_GetTick();
        
        // 检查传感器
        v5_panic_imu_check(now, imu_alive);
        v5_panic_servo_check(current_ma);
        v5_panic_temp_check(cpu_temp, servo_temp);
        v5_panic_voltage_check(voltage);
        
        // 更新
        v5_panic_update(now);
        
        HAL_Delay(10);
    }
}
```

### Python Dashboard

```bash
# 崩溃恢复专用面板
python v5_panic_dashboard.py --simulate

# 或在主面板查看
python v5_live_dashboard.py --simulate
```

---

## 六、仪表盘显示

```
┌─────────────────────────────────────────────────────┐
│              EMERGENCY LEVEL: RED                   │
├────────────────┬────────────────────────────────────┤
│  COMA MODE     │  Sensors                           │
│  Reason: IMU   │  CPU Temp: 72.3°C ████████░░       │
│                │  Servo Temp: 45.2°C █████░░░░       │
│                │  Voltage: 3.1V ██████░░░░░          │
├────────────────┴────────────────────────────────────┤
│  Fault Flags                                    │
│  [ACTIVE] IMU Missing                           │
│  [ACTIVE] Servo Overcurrent                     │
│  [OK] CPU Overheat                              │
│  [OK] Low Voltage                               │
└─────────────────────────────────────────────────────┘
```

---

## 七、恢复流程

### 7.1 自动恢复

当所有故障清除后，自动退出假死状态：

```c
if (!imu_missing && !servo_overcurrent && !watchdog_expired) {
    exit_coma_state();
}
```

### 7.2 手动恢复

```c
// 手动急停
v5_panic_emergency_stop();

// 手动恢复
v5_panic_manual_recover();
```

---

## 八、统计

| 统计项 | 说明 |
|--------|------|
| panic_count | 紧急事件总次数 |
| last_panic_time | 最后一次紧急事件时间 |
| coma_count | 进入假死次数 |

---

## 九、最佳实践

1. **及时响应**: Dashboard显示RED时立即检查硬件
2. **记录日志**: 保留故障日志用于分析
3. **分级处理**: 不同等级采取不同措施
4. **假死保护**: 宁可假死，不可真亡

---

**"安全是具身智能的第一法则"**
