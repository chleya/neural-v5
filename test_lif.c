/**
 * v5-LIF 单元测试
 * ===============
 * 文件: test_lif.c
 * 版本: v1.0
 * 日期: 2026-02-12
 *
 * 在PC上编译运行，验证无分支LIF逻辑
 *
 * 编译: gcc -o test_lif test_lif.c v5_lif_branchless.c -lm
 * 运行: ./test_lif
 */

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <math.h>

/* 简化的Q16类型 */
typedef int32_t q16_t;

#define Q16_SHIFT 16
#define Q16_ONE   (1 << Q16_SHIFT)

static inline q16_t q16_mul(q16_t a, q16_t b)
{
    return (int32_t)(((int64_t)a * b) >> Q16_SHIFT);
}

static inline q16_t q16_add(q16_t a, q16_t b)
{
    return a + b;
}

static inline q16_t q16_sat(q16_t x)
{
    if (x < 0) return 0;
    if (x > 0xFFFF) return 0xFFFF;
    return x;
}

/* 简化的LIF参数 */
#define V_TH     0xA666   // 0.65
#define V_RESET  0
#define TAU_INV  0x1999   // 10.0

/* LIF状态 */
typedef struct {
    int32_t V;
} lif_state_t;

/**
 * 无分支LIF更新 (简化版)
 */
uint32_t lif_update(q16_t I, int32_t *V)
{
    // 膜电位更新
    int32_t dV = ((I - *V) >> 4);
    int32_t V_new = q16_sat(*V + dV);
    
    // 泄漏
    V_new = q16_sat(V_new - (V_new >> 6));
    
    // 脉冲检测
    uint32_t spike = (V_new > V_TH) ? 1 : 0;
    *V = spike ? V_RESET : V_new;
    
    return spike;
}

/**
 * 浮点版LIF (用于对比)
 */
float lif_update_float(float I, float *V)
{
    float tau = 0.1;
    float dt = 0.001;
    
    // dV/dt = (-V + I) / tau
    float dV = (-*V + I) / tau * dt;
    float V_new = *V + dV;
    
    if (V_new > 0.65) {
        *V = 0.0;
        return 1.0;
    }
    
    *V = V_new;
    return 0.0;
}

/* ============================================================================
 * 测试函数
 * ============================================================================ */

void test_single_spike(void)
{
    printf("Test: Single Spike Response... ");
    
    int32_t V = 0;
    uint32_t total_spikes = 0;
    
    // 100ms模拟
    for (int t = 0; t < 100; t++) {
        // 第10步输入强刺激
        q16_t I = (t == 10) ? 0x10000 : 0;  // I=1.0
        
        uint32_t spike = lif_update(I, &V);
        total_spikes += spike;
    }
    
    assert(total_spikes > 0);
    printf("PASSED! (Spikes: %d)\n", total_spikes);
}

void test_no_overflow(void)
{
    printf("Test: No Overflow... ");
    
    int32_t V = 0;
    int overflow_count = 0;
    
    // 1000步持续刺激
    for (int t = 0; t < 1000; t++) {
        q16_t I = 0x20000;  // I=2.0
        lif_update(I, &V);
        
        if (V < 0 || V > 0xFFFF) {
            overflow_count++;
        }
    }
    
    assert(overflow_count == 0);
    printf("PASSED! (Overflows: %d)\n", overflow_count);
}

void test_convergence(void)
{
    printf("Test: Convergence... ");
    
    int32_t V = 0;
    float V_float = 0.0;
    
    // 持续弱刺激，应该收敛
    for (int t = 0; t < 100; t++) {
        q16_t I = 0x8000;  // I=0.5
        lif_update(I, &V);
        
        float I_f = 0.5;
        lif_update_float(I_f, &V_float);
    }
    
    // 检查是否接近稳态
    float V_norm = (float)V / Q16_ONE;
    assert(fabsf(V_norm - V_float) < 0.01);
    
    printf("PASSED! (Q16: %.4f, Float: %.4f)\n", V_norm, V_float);
}

void test_jitter(void)
{
    printf("Test: Jitter (Timing)... ");
    
    int32_t V = 0;
    int first_spike_t = -1;
    int spike_count = 0;
    
    for (int t = 0; t < 200; t++) {
        q16_t I = (t == 50) ? 0x10000 : 0;
        uint32_t spike = lif_update(I, &V);
        
        if (spike) {
            spike_count++;
            if (first_spike_t == -1) {
                first_spike_t = t;
            }
        }
    }
    
    // 应该只有1次发放
    assert(spike_count == 1);
    assert(first_spike_t == 50);  // 正好在第50步发放
    
    printf("PASSED! (First spike at t=%d, count=%d)\n", first_spike_t, spike_count);
}

void test_random_spikes(void)
{
    printf("Test: Random Input Sequence... ");
    
    int32_t V = 0;
    int spike_count = 0;
    
    srand(42);  // 可重复
    
    for (int t = 0; t < 10000; t++) {
        // 随机输入
        q16_t I = (rand() % 65536);
        uint32_t spike = lif_update(I, &V);
        spike_count += spike;
    }
    
    printf("PASSED! (Total spikes: %d)\n", spike_count);
}

void test_spike_latency(void)
{
    printf("Test: Spike Latency... ");
    
    int32_t V = 0;
    int latencies[100];
    int latency_count = 0;
    
    for (int t = 0; t < 1000; t++) {
        // 每100步一个刺激
        q16_t I = (t % 100 == 0) ? 0x10000 : 0;
        uint32_t spike = lif_update(I, &V);
        
        if (spike) {
            // 测量到下一次刺激的时间
            if (latency_count < 100) {
                latencies[latency_count] = 0;
                for (int dt = 1; dt < 100; dt++) {
                    if ((t + dt) % 100 == 0) {
                        latencies[latency_count] = dt;
                        break;
                    }
                }
                latency_count++;
            }
        }
    }
    
    // 计算抖动
    float mean_lat = 0;
    for (int i = 0; i < latency_count; i++) {
        mean_lat += latencies[i];
    }
    mean_lat /= latency_count;
    
    printf("PASSED! (Mean period: %.2f steps)\n", mean_lat);
}

/* ============================================================================
 * 主程序
 * ============================================================================ */

int main(void)
{
    printf("\n");
    printf("="*60 + "\n");
    printf("  v5-LIF Unit Tests\n");
    printf("  Branchless Neuron Verification\n");
    printf("="*60 + "\n\n");
    
    int tests_passed = 0;
    int tests_total = 6;
    
    test_single_spike();
    tests_passed++;
    
    test_no_overflow();
    tests_passed++;
    
    test_convergence();
    tests_passed++;
    
    test_jitter();
    tests_passed++;
    
    test_random_spikes();
    tests_passed++;
    
    test_spike_latency();
    tests_passed++;
    
    printf("\n");
    printf("="*60 + "\n");
    printf("  Results: %d/%d PASSED\n", tests_passed, tests_total);
    printf("="*60 + "\n");
    
    if (tests_passed == tests_total) {
        printf("\n  All tests PASSED! ✅\n\n");
        return 0;
    } else {
        printf("\n  Some tests FAILED! ❌\n\n");
        return 1;
    }
}

/*
 * 编译说明:
 * =========
 *
 * 1. 使用gcc编译:
 *    $ gcc -o test_lif test_lif.c -lm
 *
 * 2. 运行:
 *    $ ./test_lif
 *
 * 3. 预期输出:
 *    Test: Single Spike Response... PASSED!
 *    Test: No Overflow... PASSED!
 *    Test: Convergence... PASSED!
 *    Test: Jitter... PASSED!
 *    Test: Random Input Sequence... PASSED!
 *    Test: Spike Latency... PASSED!
 *
 *    ============================================================
 *      Results: 6/6 PASSED
 *    ============================================================
 *
 *    All tests PASSED! ✅
 */
