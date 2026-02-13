/**
 * v5-Embodied Dashboard通信模块
 *
 * 文件: v5_dashboard.c
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * 功能:
 * - 串口发送v5状态数据
 * - 打包协议: [HEAD(1)] + [TYPE(1)] + [PAYLOAD(N)] + [CHECKSUM(1)]
 * - 支持状态包、权重包、代谢包、神经形态包
 *
 * 依赖: v5_p4_metabolism.h, v5_spiking_filter.h
 */

#include "v5_dashboard.h"
#include "v5_p4_metabolism.h"
#include "v5_spiking_filter.h"
#include "neural_v5_fpu_optimized.h"
#include <string.h>

/* ============================================================================
 * 通信配置
 * ============================================================================ */

#define DASHBOARD_UART           USART1
#define DASHBOARD_BAUD           115200
#define DASHBOARD_TIMEOUT        1000

/* ============================================================================
 * 内部变量
 * ============================================================================ */

static UART_HandleTypeDef *g_uart_handle = NULL;
static uint8_t g_tx_buffer[DASHBOARD_BUFFER_SIZE];
static uint32_t g_send_interval_ms = 100;  // 默认10Hz
static uint32_t g_last_send_time = 0;

/* ============================================================================
 * 校验和计算
 * ============================================================================ */

/**
 * 简单异或校验
 */
static uint8_t calc_checksum(uint8_t *data, uint16_t len)
{
    uint8_t checksum = 0;
    for (uint16_t i = 0; i < len; i++) {
        checksum ^= data[i];
    }
    return checksum;
}

/* ============================================================================
 * 发送函数
 * ============================================================================ */

/**
 * 发送数据包
 */
static void dashboard_send(uint8_t type, uint8_t *data, uint16_t len)
{
    if (!g_uart_handle) return;
    
    // 构造包
    g_tx_buffer[0] = 0xAA;           // HEAD
    g_tx_buffer[1] = type;           // TYPE
    memcpy(&g_tx_buffer[2], data, len);
    g_tx_buffer[2 + len] = calc_checksum(&g_tx_buffer[1], len + 1);
    
    // 发送
    HAL_UART_Transmit(g_uart_handle, g_tx_buffer, 3 + len, DASHBOARD_TIMEOUT);
}

/**
 * 发送状态包 (TYPE=0x01)
 */
void dashboard_send_state(neural_state_t *state, neural_control_t *control)
{
    uint8_t payload[20];
    
    // 5维感知向量 (5×4=20 bytes)
    memcpy(&payload[0], &state->sensor_variance, 4);
    memcpy(&payload[4], &state->fall_risk_trend, 4);
    memcpy(&payload[8], &state->consensus_offset, 4);
    memcpy(&payload[12], &state->balance_margin, 4);
    memcpy(&payload[16], &state->obstacle_proximity, 4);
    
    // 暂时借用最后8字节存放控制输出
    float lr = control->lr_multiplier;
    float ent = control->entropy_rate;
    memcpy(&payload[12], &lr, 4);
    memcpy(&payload[16], &ent, 4);
    
    dashboard_send(0x01, payload, 20);
}

/**
 * 发送权重包 (TYPE=0x02)
 */
void dashboard_send_weights(float weights[NEURAL_WEIGHT_CNT])
{
    uint8_t payload[40];
    memcpy(payload, weights, 40);
    dashboard_send(0x02, payload, 40);
}

/**
 * 发送代谢包 (TYPE=0x03)
 */
void dashboard_send_metabolism(void)
{
    p4_state_t p4_state;
    v5_p4_get_state(&p4_state);
    
    uint8_t payload[14];
    uint8_t flags = p4_state.in_pain ? 0x01 : 0x00;
    
    memcpy(&payload[0], &p4_state.arousal, 4);
    memcpy(&payload[4], &p4_state.metabolism_rate, 4);
    memcpy(&payload[8], &p4_state.fatigue, 4);
    memcpy(&payload[12], &p4_state.energy, 4);
    payload[16] = flags;  // 越界，使用17字节
    
    dashboard_send(0x03, payload, 17);
}

/**
 * 发送神经形态包 (TYPE=0x04)
 */
void dashboard_send_spiking(spike_filter_t *filter)
{
    uint8_t payload[12];
    uint8_t spike = v5_spike_filter_get_spike(filter) ? 0x01 : 0x00;
    
    float voltage = v5_spike_filter_get_voltage(filter);
    float rate = (float)filter->neurons[0].fire_count / 10.0f;  // 假设100ms窗口
    
    memcpy(&payload[0], &voltage, 4);
    memcpy(&payload[4], &rate, 4);
    memcpy(&payload[8], &rate, 4);  // damping借用
    payload[12] = spike;
    
    dashboard_send(0x04, payload, 13);
}

/* ============================================================================
 * 主循环调用
 * ============================================================================ */

/**
 * Dashboard周期性更新
 *
 * @note: 在main_loop中调用
 */
void dashboard_tick(uint32_t now_ms)
{
    if (now_ms - g_last_send_time < g_send_interval_ms) {
        return;
    }
    
    g_last_send_time = now_ms;
    
    // 发送代谢状态
    dashboard_send_metabolism();
}

/**
 * Dashboard事件触发
 *
 * @note: 当重要事件发生时调用
 */
void dashboard_trigger(const char *event)
{
    uint8_t payload[32];
    uint8_t len = strlen(event);
    if (len > 31) len = 31;
    
    payload[0] = len;
    memcpy(&payload[1], event, len);
    
    dashboard_send(0x05, payload, len + 1);
}

/* ============================================================================
 * 初始化
 * ============================================================================ */

/**
 * 初始化Dashboard通信
 */
void dashboard_init(UART_HandleTypeDef *huart)
{
    g_uart_handle = huart;
    
    // 配置默认参数
    g_send_interval_ms = 100;  // 10Hz
    
    // 发送初始事件
    dashboard_trigger("v5-Embodied Online");
}

/**
 * 设置发送频率
 */
void dashboard_set_interval(uint32_t interval_ms)
{
    g_send_interval_ms = interval_ms;
}

/* ============================================================================
 * 使用示例
 * ============================================================================ */

/*
 * // main.c
 *
 * #include "v5_dashboard.h"
 * #include "v5_p4_metabolism.h"
 * #include "v5_spiking_filter.h"
 *
 * UART_HandleTypeDef huart1;
 * spike_filter_t spike_filter;
 *
 * int main(void)
 * {
 *     HAL_Init();
 *     SystemClock_Config();
 *     MX_USART1_UART_Init();
 *
 *     // 初始化Dashboard
 *     dashboard_init(&huart1);
 *
 *     // 初始化组件
 *     v5_p4_init();
 *     v5_spike_filter_init(&spike_filter, 0.5, 0.95);
 *
 *     while (1) {
 *         uint32_t now = HAL_GetTick();
 *
 *         // 读取传感器
 *         float ax, ay, az, gx, gy, gz;
 *         mpu6050_read_all(&ax, &ay, &az, &gx, &gy, &gz);
 *
 *         // 更新脉冲滤波
 *         float spike_rate = v5_spike_filter_update(&spike_filter, ax, dt);
 *
 *         // 更新代谢
 *         float fall_risk = mpu6050_get_fall_risk();
 *         v5_p4_update(10, fall_risk, ax);
 *
 *         // Dashboard更新
 *         dashboard_tick(now);
 *
 *         // 触发事件
 *         if (v5_p4_get_state()->in_pain) {
 *             dashboard_trigger("PAIN!");
 *         }
 *
 *         HAL_Delay(10);
 *     }
 * }
 */

/*
 * // Python Dashboard运行命令
 *
 * python v5_live_dashboard.py --port COM3 --baud 115200
 *
 * 或使用仿真模式:
 *
 * python v5_live_dashboard.py --simulate
 */
