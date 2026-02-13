/**
 * v5-LLM Interface - 大模型指令接口
 * ==================================
 * 文件: v5_llm.c
 * 版本: v1.0
 * 日期: 2026-02-12
 *
 * 功能: LLM指令 → 行为参数映射
 * 核心理念: 语义→动力学解耦
 */

#include "v5_llm.h"
#include <string.h>

/* ============================================================================
 * 配置
 * ============================================================================ */

#define CMD_QUEUE_SIZE     4       // 指令队列大小
#define CMD_TIMEOUT_DEFAULT 5000   // 默认超时(ms)
#define SMOOTHING_ALPHA    0.2f   // 低通滤波系数

/* ============================================================================
 * 状态
 * ============================================================================ */

static struct {
    // 指令队列 (环形)
    LLM_Command_t queue[CMD_QUEUE_SIZE];
    uint8_t head;
    uint8_t tail;
    uint8_t count;
    
    // 当前指令
    LLM_Command_t current_cmd;
    
    // 行为参数 (带滤波)
    Behavior_Params_t behavior;
    
    // 统计
    uint32_t commands_received;
    uint32_t commands_executed;
    uint32_t timeouts;
    uint32_t queue_full_count;
    
} g_llm;

/* ============================================================================
 * 指令队列操作
 * ============================================================================ */

static int v5_llm_queue_push(LLM_Command_t *cmd)
{
    if (g_llm.count >= CMD_QUEUE_SIZE) {
        g_llm.queue_full_count++;
        return -1;  // 队列满
    }
    
    g_llm.queue[g_llm.head] = *cmd;
    g_llm.head = (g_llm.head + 1) % CMD_QUEUE_SIZE;
    g_llm.count++;
    g_llm.commands_received++;
    
    return 0;
}

static int v5_llm_queue_pop(LLM_Command_t *cmd)
{
    if (g_llm.count == 0) {
        return -1;  // 队列空
    }
    
    *cmd = g_llm.queue[g_llm.tail];
    g_llm.tail = (g_llm.tail + 1) % CMD_QUEUE_SIZE;
    g_llm.count--;
    g_llm.commands_executed++;
    
    return 0;
}

static int v5_llm_queue_is_empty(void)
{
    return g_llm.count == 0;
}

/* ============================================================================
 * 映射函数
 * ============================================================================ */

/**
 * v5_llm_command_to_delta - 稳定性 → δ映射
 *
 * 映射: stability (0~1) → delta (0.05~0.20)
 *
 * 稳定性高 → δ小 (紧耦合, 精确)
 * 稳定性低 → δ大 (松耦合, 鲁棒)
 */
float v5_llm_command_to_delta(float stability)
{
    // 限制范围
    if (stability < 0.0f) stability = 0.0f;
    if (stability > 1.0f) stability = 1.0f;
    
    // 线性映射: 1.0 → 0.05, 0.0 → 0.20
    float delta = 0.20f - stability * 0.15f;
    
    return delta;
}

/**
 * v5_llm_urgency_to_metabolism - 紧急度 → 代谢映射
 *
 * 映射: urgency (0~3) → metabolism (0~2)
 *
 * 0=IDLE:     METABOLISM_SLEEP (168MHz)
 * 1=NORMAL:   METABOLISM_NORMAL (336MHz)
 * 2=FAST:     METABOLISM_BOOST (420MHz)
 * 3=URGENT:   METABOLISM_BOOST + 优先级提升
 */
float v5_llm_urgency_to_metabolism(uint8_t urgency)
{
    if (urgency > 3) urgency = 3;
    
    // 直接映射
    return (float)urgency;
}

/* ============================================================================
 * 行为参数更新
 * ============================================================================ */

/**
 * v5_llm_update_behavior - 更新行为参数
 *
 * 将LLM指令映射为底层控制参数
 */
void v5_llm_update_behavior(LLM_Command_t *cmd, Behavior_Params_t *params)
{
    // 1. 映射参数
    params->delta = v5_llm_command_to_delta(cmd->stability);
    params->metabolism = v5_llm_urgency_to_metabolism(cmd->urgency);
    params->speed_scale = cmd->vec_x;
    params->turn_scale = cmd->vec_y;
}

/**
 * v5_llm_apply_smoothing - 低通滤波
 *
 * 防止指令抖动导致机器人抽搐
 */
void v5_llm_apply_smoothing(Behavior_Params_t *target, 
                            Behavior_Params_t *current,
                            float alpha)
{
    if (alpha <= 0.0f) alpha = SMOOTHING_ALPHA;
    if (alpha >= 1.0f) alpha = 1.0f;
    
    current->filt_delta = alpha * target->delta + (1.0f - alpha) * current->filt_delta;
    current->filt_metabolism = alpha * target->metabolism + (1.0f - alpha) * current->filt_metabolism;
    current->filt_speed = alpha * target->speed_scale + (1.0f - alpha) * current->filt_speed;
    current->filt_turn = alpha * target->turn_scale + (1.0f - alpha) * current->filt_turn;
}

/**
 * v5_llm_timeout_check - 检查指令超时
 */
int v5_llm_timeout_check(LLM_Command_t *cmd, uint32_t now_ms)
{
    if (cmd->timeout_ms == 0) {
        cmd->timeout_ms = CMD_TIMEOUT_DEFAULT;
    }
    
    if (now_ms - cmd->timestamp > cmd->timeout_ms) {
        g_llm.timeouts++;
        return 1;  // 超时
    }
    
    return 0;  // 未超时
}

/* ============================================================================
 * 初始化
 * ============================================================================ */

void v5_llm_init(void)
{
    memset(&g_llm, 0, sizeof(g_llm));
    
    // 初始化默认指令
    g_llm.current_cmd = v5_llm_get_default();
    
    // 初始化行为参数
    g_llm.behavior.delta = v5_llm_command_to_delta(g_llm.current_cmd.stability);
    g_llm.behavior.metabolism = v5_llm_urgency_to_metabolism(g_llm.current_cmd.urgency);
    g_llm.behavior.speed_scale = g_llm.current_cmd.vec_x;
    g_llm.behavior.turn_scale = g_llm.current_cmd.vec_y;
    
    // 初始化滤波状态
    g_llm.behavior.filt_delta = g_llm.behavior.delta;
    g_llm.behavior.filt_metabolism = g_llm.behavior.metabolism;
    g_llm.behavior.filt_speed = g_llm.behavior.speed_scale;
    g_llm.behavior.filt_turn = g_llm.behavior.turn_scale;
}

/**
 * v5_llm_get_default - 获取默认指令
 */
LLM_Command_t v5_llm_get_default(void)
{
    LLM_Command_t cmd = {
        .vec_x = 0.0f,
        .vec_y = 0.0f,
        .stability = 0.8f,
        .urgency = 0,
        .timestamp = 0,
        .timeout_ms = CMD_TIMEOUT_DEFAULT
    };
    return cmd;
}

/* ============================================================================
 * 指令操作
 * ============================================================================ */

/**
 * v5_llm_push_command - 推送新指令 (非阻塞)
 */
int v5_llm_push_command(LLM_Command_t cmd)
{
    // 更新时间戳
    cmd.timestamp = HAL_GetTick();
    
    return v5_llm_queue_push(&cmd);
}

/**
 * v5_llm_pop_command - 取出当前指令 (非阻塞)
 */
int v5_llm_pop_command(LLM_Command_t *cmd)
{
    return v5_llm_queue_pop(cmd);
}

/**
 * v5_llm_process - 处理新指令 (在共识层调用)
 *
 * @return: 1有新指令处理, 0无
 */
int v5_llm_process(uint32_t now_ms)
{
    LLM_Command_t cmd;
    
    // 检查队列
    if (v5_llm_queue_is_empty()) {
        return 0;
    }
    
    // 取出指令
    if (v5_llm_queue_pop(&cmd) != 0) {
        return 0;
    }
    
    // 检查超时
    if (v5_llm_timeout_check(&cmd, now_ms)) {
        // 超时, 使用默认指令
        cmd = v5_llm_get_default();
    }
    
    // 更新当前指令
    g_llm.current_cmd = cmd;
    
    // 映射到行为参数
    Behavior_Params_t target;
    v5_llm_update_behavior(&cmd, &target);
    
    // 应用低通滤波
    v5_llm_apply_smoothing(&target, &g_llm.behavior, SMOOTHING_ALPHA);
    
    return 1;
}

/**
 * v5_llm_tick - LLM接口主循环 (在共识层调用)
 */
void v5_llm_tick(uint32_t now_ms)
{
    v5_llm_process(now_ms);
}

/**
 * v5_llm_get_behavior - 获取当前行为参数
 */
Behavior_Params_t v5_llm_get_behavior(void)
{
    return g_llm.behavior;
}

/**
 * v5_llm_get_delta - 获取滤波后的δ
 */
float v5_llm_get_delta(void)
{
    return g_llm.behavior.filt_delta;
}

/**
 * v5_llm_get_metabolism - 获取滤波后的代谢
 */
float v5_llm_get_metabolism(void)
{
    return g_llm.behavior.filt_metabolism;
}

/* ============================================================================
 * 调试输出
 * ============================================================================ */

/**
 * v5_llm_print_status - 打印LLM接口状态
 */
void v5_llm_print_status(void)
{
    printf("\n[LLM Interface Status]");
    printf("\n  Queue: %d/%d", g_llm.count, CMD_QUEUE_SIZE);
    printf("\n  Received: %lu", g_llm.commands_received);
    printf("\n  Executed: %lu", g_llm.commands_executed);
    printf("\n  Timeouts: %lu", g_llm.timeouts);
    printf("\n  Queue Full: %lu", g_llm.queue_full_count);
    printf("\n");
    printf("\n  Current Command:");
    printf("\n    vec_x: %.2f, vec_y: %.2f", 
           g_llm.current_cmd.vec_x, g_llm.current_cmd.vec_y);
    printf("\n    stability: %.2f, urgency: %d",
           g_llm.current_cmd.stability, g_llm.current_cmd.urgency);
    printf("\n");
    printf("\n  Behavior (Filtered):");
    printf("\n    delta: %.4f, metabolism: %.2f",
           g_llm.behavior.filt_delta, g_llm.behavior.filt_metabolism);
    printf("\n    speed: %.2f, turn: %.2f",
           g_llm.behavior.filt_speed, g_llm.behavior.filt_turn);
}

/* ============================================================================
 * 辅助函数
 * ============================================================================ */

/**
 * v5_llm_create_mode_cmd - 创建模式指令
 */
LLM_Command_t v5_llm_create_mode_cmd(float vec_x, float vec_y,
                                      float stability, uint8_t urgency,
                                      uint32_t timeout_ms)
{
    LLM_Command_t cmd = {
        .vec_x = vec_x,
        .vec_y = vec_y,
        .stability = stability,
        .urgency = urgency,
        .timestamp = HAL_GetTick(),
        .timeout_ms = timeout_ms
    };
    return cmd;
}

/**
 * v5_llm_parse_json_command - 解析JSON指令 (未来扩展)
 *
 * @note: 实际实现需要JSON解析库
 */
#if 0
int v5_llm_parse_json_command(const char *json, LLM_Command_t *cmd)
{
    // TODO: 实现JSON解析
    // 期望格式: {"vec_x": 0.5, "vec_y": 0.0, "stability": 0.7, "urgency": 1}
    
    return -1;  // 未实现
}
#endif

/**
 * v5_llm_emergency_stop - 紧急停止
 */
void v5_llm_emergency_stop(void)
{
    LLM_Command_t stop_cmd = {
        .vec_x = 0.0f,
        .vec_y = 0.0f,
        .stability = 1.0f,  // 最大稳定性
        .urgency = 3,        // 最高优先级
        .timestamp = HAL_GetTick(),
        .timeout_ms = 1000  // 短超时
    };
    
    v5_llm_push_command(stop_cmd);
}
