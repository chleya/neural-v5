/**
 * v5-P6 MVP: Minimal Viable Prototype 头文件
 */

#ifndef V5_P6_MVP_H
#define V5_P6_MVP_H

#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include "neural_v5_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量定义
 * ============================================================================ */

// 节点配置
#define NODE_COUNT         8       // 节点总数
#define SENSOR_COUNT       5       // 传感器数量
#define QUASI_ITER_MAX     3       // 准共识最大迭代
#define QUASI_THRESHOLD    0.01f   // 准共识收敛阈值

// 节点索引
#define SPINE_NODE         0       // 骨干节点 (脊柱总线)
#define JOINT_START        1       // 关节起始
#define JOINT_END          4       // 关节结束
#define PERIPHERAL_START   5       // 末梢起始

// λ边界阈值
#define LAMBDA_THRESHOLD_NORMAL    1.0f
#define LAMBDA_THRESHOLD_STRICT    0.8f

// 节点权重
extern float NODE_WEIGHT[NODE_COUNT];

// 时钟周期 (168MHz)
#define CYCLES_PER_MS      168000

/* ============================================================================
 * LLM指令接口 (新增)
 * ============================================================================ */

/**
 * LLM_Command_t - 大模型指令结构体
 *
 * 核心理念: 语义→动力学映射
 * 大模型输出高层语义, 转换为底层控制参数
 */

typedef struct {
    float vec_x;           // 前进/后退强度 (-1.0 ~ 1.0)
                          // 负=后退, 正=前进
    
    float vec_y;           // 转向强度 (-1.0 ~ 1.0)
                          // 负=左转, 正=右转
    
    float stability;       // 稳定性优先度 (0.0 ~ 1.0)
                          // 1.0=完全稳定, 0.0=完全鲁棒
                          // 影响δ (准共识阈值)
    
    uint8_t urgency;      // 紧急程度 (0 ~ 3)
                          // 0=IDLE, 1=NORMAL, 2=FAST, 3=URGENT
                          // 影响μ (代谢模式)
    
    uint32_t timestamp;   // 指令时间戳
    uint32_t timeout_ms;  // 指令超时时间
    
} LLM_Command_t;

// 预设模式
#define LLM_MODE_IDLE       {0.0f, 0.0f, 0.8f, 0, 0, 0}
#define LLM_MODE_PRECISION  {0.0f, 0.0f, 0.95f, 1, 0, 5000}
#define LLM_MODE_NORMAL     {0.5f, 0.0f, 0.7f, 1, 0, 5000}
#define LLM_MODE_EXPLORE   {0.8f, 0.0f, 0.5f, 2, 0, 10000}
#define LLM_MODE_URGENT    {1.0f, 0.0f, 0.3f, 3, 0, 2000}
#define LLM_MODE_TURN_L    {0.0f, -0.5f, 0.6f, 1, 0, 3000}
#define LLM_MODE_TURN_R    {0.0f, 0.5f, 0.6f, 1, 0, 3000}

/* ============================================================================
 * 行为参数 (内部使用)
 * ============================================================================ */

typedef struct {
    // 映射后的行为参数
    float delta;           // 准共识阈值 (从stability映射)
    float metabolism;     // 代谢模式 (从urgency映射)
    float speed_scale;    // 速度缩放 (从vec_x映射)
    float turn_scale;    // 转向缩放 (从vec_y映射)
    
    // 低通滤波状态
    float filt_delta;
    float filt_metabolism;
    float filt_speed;
    float filt_turn;
    
} Behavior_Params_t;

/* ============================================================================
 * 状态枚举
 * ============================================================================ */

typedef enum {
    NOMINAL = 0,   // 稳态
    STRESSED,      // 受压
    DEGRADED,      // 降级
    REFLEX         // 反射 (本能接管)
} p6_state_t;

typedef enum {
    DEGRADED_OVERFLOW = 1,  // λ越界
    DEGRADED_TIMEOUT,        // 时限超时
    DEGRADED_NODE_FAIL       // 节点失效
} degradation_cause_t;

/* ============================================================================
 * 数据结构
 * ============================================================================ */

// P6状态
typedef struct {
    // 传感器数据
    float sensors[SENSOR_COUNT];
    
    // LIF输出
    float lif_output[SENSOR_COUNT];
    float lif_state[SENSOR_COUNT];
    
    // 共识值
    float consensus_values[NODE_COUNT];
    
    // 节点状态
    uint8_t node_active[NODE_COUNT];
    
    // 控制输出
    struct {
        int16_t pwm_left;
        int16_t pwm_right;
        float lr_multiplier;
        float entropy_rate;
    } control;
    
    // SPCPB参数
    float lambda_threshold;
    float alpha;
    
    // 状态标志
    uint8_t instinct_override;
    
} p6_state_t;

// 统计
typedef struct {
    uint32_t tick_count;
    uint32_t instinct_executed;
    uint32_t consensus_executed;
    uint32_t spcpb_checks;
    uint32_t deadline_miss_instinct;
    uint32_t deadline_miss_consensus;
    float    current_lambda;
    uint8_t  current_state;
} p6_stats_t;

/* ============================================================================
 * LLM接口函数声明 (新增)
 * ============================================================================ */

/**
 * v5_llm_init - 初始化LLM指令接口
 */
void v5_llm_init(void);

/**
 * v5_llm_push_command - 推送新指令 (非阻塞)
 *
 * @param cmd: 新指令
 * @return: 0成功, -1队列满
 */
int v5_llm_push_command(LLM_Command_t cmd);

/**
 * v5_llm_pop_command - 取出当前指令 (非阻塞)
 *
 * @param cmd: 输出指令
 * @return: 0有指令, -1无新指令
 */
int v5_llm_pop_command(LLM_Command_t *cmd);

/**
 * v5_llm_update_behavior - 更新行为参数
 *
 * 将LLM指令映射为δ-μ参数
 */
void v5_llm_update_behavior(LLM_Command_t *cmd, Behavior_Params_t *params);

/**
 * v5_llm_apply_smoothing - 应用低通滤波
 *
 * 防止指令抖动
 */
void v5_llm_apply_smoothing(Behavior_Params_t *target, 
                            Behavior_Params_t *current,
                            float alpha);

/**
 * v5_llm_timeout_check - 检查指令超时
 *
 * @return: 1超时, 0未超时
 */
int v5_llm_timeout_check(LLM_Command_t *cmd, uint32_t now_ms);

/**
 * v5_llm_get_default - 获取默认指令
 */
LLM_Command_t v5_llm_get_default(void);

/**
 * v5_llm_print_status - 打印LLM接口状态
 */
void v5_llm_print_status(void);

/**
 * v5_llm_command_to_delta - 稳定性 → δ映射
 */
float v5_llm_command_to_delta(float stability);

/**
 * v5_llm_urgency_to_metabolism - 紧急度 → 代谢映射
 */
float v5_llm_urgency_to_metabolism(uint8_t urgency);

/* ============================================================================
 * 外部函数声明
 * ============================================================================ */

/**
 * 初始化P6 MVP
 */
void v6_p6_init(void);

/**
 * P6主循环 (在SysTick中断中调用, 1ms周期)
 */
void v6_p6_tick(uint32_t now_ms);

/**
 * 准共识层主循环
 */
void v5_quasi_consensus_tick(uint32_t now_ms);

/**
 * SPCPB边界检查
 */
void v5_spcpb_check(uint32_t now_ms);

/**
 * 处理降级
 */
void p6_handle_degradation(p6_state_t new_state);

/**
 * 获取统计
 */
void v6_p6_get_stats(p6_stats_t *stats);

/**
 * 打印状态 (调试)
 */
void v6_p6_print_status(void);

/* ============================================================================
 * 依赖组件 (由其他文件提供)
 * ============================================================================ */

// LIF神经元
void v5_lif_init(void);
float v5_lif_update_int(float input, float *state);

// 本能层
void v5_instinct_init(void);
void v5_instinct_tick(uint32_t now_ms);
void v5_instinct_emergency(void);

// 代谢管理
void v5_metabolism_init(void);
void v5_metabolism_set_mode(uint8_t mode);

// SPCPB
void v5_spcpb_init(void);

// 传感器
void v5_sensor_read(float *data);

// 控制输出
void v5_control_output(float *consensus, p6_control_t *control);
void v5_pwm_set(int16_t left, int16_t right);

// 拓扑重构
void v5_topology_reconstruct(void);

// 共识迭代
float v5_consensus_iteration(float *values);

#ifdef __cplusplus
}
#endif

#endif // V5_P6_MVP_H
