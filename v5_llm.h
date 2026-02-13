/**
 * v5-LLM Interface 头文件
 */

#ifndef V5_LLM_H
#define V5_LLM_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量
 * ============================================================================ */

#define CMD_QUEUE_SIZE     4
#define CMD_TIMEOUT_DEFAULT 5000
#define SMOOTHING_ALPHA    0.2f

/* ============================================================================
 * 类型定义
 * ============================================================================ */

/**
 * LLM_Command_t - 大模型指令结构体
 */
typedef struct {
    float vec_x;           // 前进/后退 (-1.0 ~ 1.0)
    float vec_y;           // 转向 (-1.0 ~ 1.0)
    float stability;       // 稳定性 (0.0 ~ 1.0)
    uint8_t urgency;       // 紧急度 (0 ~ 3)
    uint32_t timestamp;    // 时间戳
    uint32_t timeout_ms;   // 超时时间
} LLM_Command_t;

/**
 * Behavior_Params_t - 行为参数
 */
typedef struct {
    float delta;           // 准共识阈值
    float metabolism;      // 代谢模式
    float speed_scale;     // 速度缩放
    float turn_scale;      // 转向缩放
    
    float filt_delta;      // 滤波后
    float filt_metabolism;
    float filt_speed;
    float filt_turn;
} Behavior_Params_t;

/* ============================================================================
 * 预设模式
 * ============================================================================ */

#define LLM_MODE_IDLE       {0.0f, 0.0f, 0.8f, 0, 0, 0}
#define LLM_MODE_PRECISION  {0.0f, 0.0f, 0.95f, 1, 0, 5000}
#define LLM_MODE_NORMAL     {0.5f, 0.0f, 0.7f, 1, 0, 5000}
#define LLM_MODE_EXPLORE   {0.8f, 0.0f, 0.5f, 2, 0, 10000}
#define LLM_MODE_URGENT    {1.0f, 0.0f, 0.3f, 3, 0, 2000}
#define LLM_MODE_TURN_L    {0.0f, -0.5f, 0.6f, 1, 0, 3000}
#define LLM_MODE_TURN_R    {0.0f, 0.5f, 0.6f, 1, 0, 3000}

/* ============================================================================
 * 函数声明
 * ============================================================================ */

/**
 * 初始化LLM接口
 */
void v5_llm_init(void);

/**
 * 推送新指令 (非阻塞)
 * @return: 0成功, -1队列满
 */
int v5_llm_push_command(LLM_Command_t cmd);

/**
 * 取出当前指令 (非阻塞)
 * @return: 0有指令, -1无新指令
 */
int v5_llm_pop_command(LLM_Command_t *cmd);

/**
 * 处理新指令 (在共识层调用)
 * @return: 1有新指令, 0无
 */
int v5_llm_process(uint32_t now_ms);

/**
 * LLM接口主循环
 */
void v5_llm_tick(uint32_t now_ms);

/**
 * 获取当前行为参数
 */
Behavior_Params_t v5_llm_get_behavior(void);

/**
 * 获取滤波后的δ
 */
float v5_llm_get_delta(void);

/**
 * 获取滤波后的代谢
 */
float v5_llm_get_metabolism(void);

/**
 * 更新行为参数
 */
void v5_llm_update_behavior(LLM_Command_t *cmd, Behavior_Params_t *params);

/**
 * 应用低通滤波
 */
void v5_llm_apply_smoothing(Behavior_Params_t *target, 
                            Behavior_Params_t *current,
                            float alpha);

/**
 * 检查指令超时
 */
int v5_llm_timeout_check(LLM_Command_t *cmd, uint32_t now_ms);

/**
 * 获取默认指令
 */
LLM_Command_t v5_llm_get_default(void);

/**
 * 创建模式指令
 */
LLM_Command_t v5_llm_create_mode_cmd(float vec_x, float vec_y,
                                      float stability, uint8_t urgency,
                                      uint32_t timeout_ms);

/**
 * 紧急停止
 */
void v5_llm_emergency_stop(void);

/**
 * 打印状态
 */
void v5_llm_print_status(void);

/**
 * 稳定性 → δ映射
 */
float v5_llm_command_to_delta(float stability);

/**
 * 紧急度 → 代谢映射
 */
float v5_llm_urgency_to_metabolism(uint8_t urgency);

#ifdef __cplusplus
}
#endif

#endif // V5_LLM_H
