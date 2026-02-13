/**
 * v5-Embodied Maiden Voyage - STM32首航模块
 *
 * 文件: v5_maiden_voyage.c
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * 功能:
 * - 以100Hz频率发送IMU数据包
 * - 支持链路压测
 * - 支持噪声校准数据发送
 *
 * 协议:
 * [HEAD=0xAA] [TYPE=0x01] [ax,ay,az,lr,ent (5×4=20)] [CHECKSUM]
 */

#include "v5_maiden_voyage.h"
#include "v5_dashboard.h"
#include "mpu6050_minimal.h"
#include "neural_v5_fpu_optimized.h"
#include <string.h>

/* ============================================================================
 * 配置
 * ============================================================================ */

#define MAIDEN_SEND_INTERVAL_MS    10   // 100Hz
#define MAIDEN_PACKET_TYPE        0x01

/* ============================================================================
 * 内部状态
 * ============================================================================ */

static uint32_t g_last_send_time = 0;
static uint32_t g_packet_count = 0;
static uint8_t g_tx_buffer[32];  // 足够容纳数据包

/* ============================================================================
 * 校验和
 * ============================================================================ */

static uint8_t calc_checksum(uint8_t *data, uint16_t len)
{
    uint8_t checksum = 0;
    for (uint16_t i = 0; i < len; i++) {
        checksum ^= data[i];
    }
    return checksum;
}

/* ============================================================================
 * 发送IMU数据包
 * ============================================================================ */

/**
 * maiden_send_imu_packet - 发送IMU数据包
 *
 * @param ax, ay, az: 加速度 (g)
 * @param lr: 学习率乘数
 * @param entropy: 熵增率
 */
void maiden_send_imu_packet(float ax, float ay, float az, float lr, float entropy)
{
    // 构造数据包
    g_tx_buffer[0] = 0xAA;           // HEAD
    g_tx_buffer[1] = MAIDEN_PACKET_TYPE;  // TYPE
    
    // PAYLOAD: 5×4 = 20 bytes
    memcpy(&g_tx_buffer[2], &ax, 4);
    memcpy(&g_tx_buffer[6], &ay, 4);
    memcpy(&g_tx_buffer[10], &az, 4);
    memcpy(&g_tx_buffer[14], &lr, 4);
    memcpy(&g_tx_buffer[18], &entropy, 4);
    
    // CHECKSUM
    g_tx_buffer[22] = calc_checksum(&g_tx_buffer[1], 21);
    
    // 发送 (通过UART)
    // 注意: 这里需要根据实际硬件配置发送
    // HAL_UART_Transmit(&huart1, g_tx_buffer, 23, HAL_MAX_DELAY);
    
    g_packet_count++;
}

/**
 * maiden_tick - 首航主循环
 *
 * @note: 在main_loop中以最高优先级调用
 */
void maiden_tick(uint32_t now_ms)
{
    static uint32_t last_stat_time = 0;
    
    // 100Hz固定频率发送
    if (now_ms - g_last_send_time < MAIDEN_SEND_INTERVAL_MS) {
        return;
    }
    g_last_send_time = now_ms;
    
    // 读取MPU6050
    float ax, ay, az, gx, gy, gz;
    mpu6050_read_all(&ax, &ay, &az, &gx, &gy, &gz);
    
    // 简化: 使用加速度幅值作为lr和entropy的演示值
    float magnitude = sqrtf(ax*ax + ay*ay + az*az);
    float lr = 1.0f;
    float entropy = magnitude;  // 运动越剧烈，entropy越高
    
    // 发送数据包
    maiden_send_imu_packet(ax, ay, az, lr, entropy);
    
    // 每秒打印统计
    if (now_ms - last_stat_time >= 1000) {
        last_stat_time = now_ms;
        // 可以通过Dashboard发送统计
    }
}

/**
 * maiden_get_packet_count - 获取发送包数
 */
uint32_t maiden_get_packet_count(void)
{
    return g_packet_count;
}

/**
 * maiden_reset - 重置
 */
void maiden_reset(void)
{
    g_last_send_time = 0;
    g_packet_count = 0;
}

/* ============================================================================
 * 链路压测支持
 * ============================================================================ */

#ifdef MAIDEN_ENABLE_STRESS_TEST

static uint32_t g_stress_start_time = 0;
static uint32_t g_stress_packets = 0;
static uint32_t g_stress_errors = 0;

/**
 * maiden_start_stress_test - 开始压测
 */
void maiden_start_stress_test(void)
{
    g_stress_start_time = HAL_GetTick();
    g_stress_packets = 0;
    g_stress_errors = 0;
    
    dashboard_trigger("MAIDEN: STRESS_TEST_START");
}

/**
 * maiden_end_stress_test - 结束压测
 */
void maiden_end_stress_test(void)
{
    uint32_t duration = HAL_GetTick() - g_stress_start_time;
    float rate = g_stress_packets / (duration / 1000.0f);
    
    char msg[64];
    snprintf(msg, sizeof(msg), "MAIDEN: RATE=%.1fHz, ERRORS=%lu", rate, g_stress_errors);
    dashboard_trigger(msg);
}

#endif /* MAIDEN_ENABLE_STRESS_TEST */

/* ============================================================================
 * 使用示例
 * ============================================================================ */

/*
 * // main.c
 *
 * #include "v5_maiden_voyage.h"
 * #include "v5_dashboard.h"
 * #include "mpu6050_minimal.h"
 *
 * int main(void)
 * {
 *     HAL_Init();
 *     SystemClock_Config();
 *     MX_I2C1_Init();
 *     MX_USART1_UART_Init();
 *
 *     // 初始化
 *     mpu6050_init();
 *     dashboard_init(&huart1);
 *     maiden_reset();
 *
 *     dashboard_trigger("MAIDEN: READY");
 *
 *     while (1) {
 *         uint32_t now = HAL_GetTick();
 *
 *         // 首航诊断 (最高优先级)
 *         maiden_tick(now);
 *
 *         HAL_Delay(1);  // 1ms循环
 *     }
 * }
 */

/*
 * // Python端运行
 *
 * # 链路压测
 * python v5_maiden_voyage.py --port COM3 --test link
 *
 * # 噪声校准
 * python v5_maiden_voyage.py --port COM3 --test noise
 *
 * # 第一帧可视化
 * python v5_maiden_voyage.py --port COM3 --test first
 *
 * # 全部运行
 * python v5_maiden_voyage.py --port COM3
 */
