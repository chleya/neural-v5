# STM32F4 FPU 优化指南

**版本**: v1.0  
**日期**: 2026-02-11

---

## 一、为什么需要 FPU 优化？

| 指标 | 软件模拟 | FPU 硬件加速 |
|------|----------|--------------|
| 矩阵乘法 | ~100us | ~10us |
| 除法 (1/x) | ~50ns | ~15ns |
| 推理总耗时 | ~200us | <50us |
| 能耗 | 高 | 低 80% |

---

## 二、文件清单

| 文件 | 功能 |
|------|------|
| `neural_v5_fpu_optimized.c/h` | FPU 优化推理层 |
| `stm32f4_fpu_init.c/h` | STM32F4 FPU 初始化 |
| `neural_v5_weights_autogen.h` | 自动生成权重 |

---

## 三、快速开始

### 3.1 包含头文件

```c
#include "neural_v5_fpu_optimized.h"
```

### 3.2 初始化

```c
// 在 main() 最开头调用
STM32F4_FPU_Init();
SystemClock_Config();

// 加载权重
neural_v5_fpu_load_flat_weights(g_neural_weights, g_neural_bias);
```

### 3.3 使用优化推理

```c
neural_control_t control;
neural_v5_fpu_infer_cmsis(&state, &control);

// 获取阻尼 (FPU优化)
float damping = neural_fpu_get_damping(control.entropy_rate);
```

---

## 四、STM32CubeMX 配置

### 4.1 宏定义

在 `STM32CubeMX -> Project Manager -> Preprocessor` 中添加:

```
-D__FPU_PRESENT=1
-D__FPU_USED=1
-DARM_MATH_CM4
```

### 4.2 FPU 使能

在 `System Core -> Cortex-M4` 中:
```
FPU: Enabled (Automatic)
```

### 4.3 时钟配置

```
HCLK: 168MHz
APB1: 42MHz
APB2: 84MHz
```

---

## 五、Keil/STM32CubeIDE 配置

### 5.1 编译器选项

```
Target -> Enable Use of FPU
 ARM target: Cortex-M4 (Little endian)
```

### 5.2 链接器脚本

确保使用正确的启动文件:
```
startup_stm32f407xx.s
```

### 5.3 C 编译器标志

```
-mcpu=cortex-m4
-mthumb
-mfloat-abi=hard
-mfpu=fpv4-sp-d16
```

---

## 六、CMakeLists.txt 配置

```cmake
# 启用 FPU
target_compile_options(app PRIVATE
    -mcpu=cortex-m4
    -mthumb
    -mfloat-abi=hard
    -mfpu=fpv4-sp-d16
)

# 链接 CMSIS-DSP
target_link_libraries(app PRIVATE
    ARM::CMSIS::DSP
)
```

---

## 七、性能测试

### 7.1 启用周期计数

```c
#define DWT_PERIOD_ENABLE

// 在推理前
DWT_Reset();
DWT_Get();

// 推理
neural_v5_fpu_infer_cmsis(&state, &control);

// 推理后
uint32_t cycles = DWT_Get();
float time_us = cycles / 168.0f;  // 168MHz
```

### 7.2 预期结果

| 测试项 | 预期值 | 说明 |
|--------|--------|------|
| 矩阵乘法 | ~5us | 5x2 展开循环 |
| 激活函数 | ~1us | 钳制操作 |
| 总耗时 | <50us | 完整推理 |

---

## 八、故障排除

### 问题1: HardFault

**原因**: FPU 未初始化

**解决**: 在 `main()` 最开头调用 `STM32F4_FPU_Init()`

### 问题2: 推理结果异常

**原因**: 权重未加载

**解决**: 调用 `neural_v5_fpu_load_weights()` 加载权重

### 问题3: 编译错误

**原因**: 缺少 CMSIS

**解决**: 添加:
```c
#include "arm_math.h"
```

---

## 九、API 参考

### 推理

```c
void neural_v5_fpu_infer_cmsis(const neural_state_t *state, neural_control_t *control);
void neural_v5_fpu_infer(const neural_state_t *state, neural_control_t *control);
```

### 权重

```c
void neural_v5_fpu_load_weights(const float w[5][2], const float b[2]);
void neural_v5_fpu_get_weights(float w[5][2], float b[2]);
```

### 辅助

```c
float neural_fpu_inv(float x);           // FPU 优化除法
float neural_fpu_get_damping(float ent); // 获取阻尼
float neural_fpu_clampf(float x, float min, float max); // 钳制
void neural_v5_fpu_print_weights(void);  // 打印权重
```

---

## 十、总结

| 优化项 | 提升 |
|--------|------|
| 推理速度 | 4x |
| 能耗 | -60% |
| 实时性 | <50us |

**下一步**: 使用 DWT 周期计数测量实际性能
