/**
 * v5-P6 MVP: Minimal Viable Prototype - 完整版
 * ==============================================
 * 文件: v5_p6_mvp.c
 * 版本: v2.0
 * 日期: 2026-02-12
 *
 * 核心理念: 从认知到行动的物理闭环
 * 整合: Layer1(本能) + Layer2(共识) + Layer3(安全)
 *
 * 架构图:
 * ┌─────────────────────────────────────────────────────┐
 * │                  P6 MVP Core                          │
 * ├─────────────────────────────────────────────────────┤
 * │  Layer 1: INSTINCT (硬实时, 1ms)                     │
 * │    - IMU原始读取                                      │
 * │    - 平衡反射                                        │
 * │    - 跌倒保护                                        │
 * ├─────────────────────────────────────────────────────┤
 * │  Layer 2: CONSENSUS (软实时, 10ms)                  │
 * │    - EKF姿态融合                                     │
 * │    - λ计算 (残差)                                    │
 * │    - 准共识迭代                                      │
 * │    - LLM指令处理                                     │
 * │    - 控制输出生成                                    │
 * ├─────────────────────────────────────────────────────┤
 * │  Layer 3: SPCPB (安全监控, 50ms)                     │
 * │    - λ边界检查                                       │
 * │    - 状态机管理                                      │
 * │    - 黑匣子记录                                      │
 * └─────────────────────────────────────────────────────┘
 */

#include "v5_p6_mvp.h"
#include "v5_instinct.h"
#include "v5_ekf_minimal.h"
#include "v5_llm.h"
#include "v5_metabolism.h"
#include "v5_control_output.h"
#include "v5_spcpb_lut.h"
#include "v5_blackbox_v2.h"
#include "v5_safety_polishing.h"
#include "v5_adaptor.h"  // 🆕 安全补丁

/* ============================================================================
 * 配置
 * ============================================================================ */

// 周期定义 (ms)
#define TICK_INSTINCT      1       // 本能层: 1ms
#define TICK_CONSENSUS     10      // 共识层: 10ms
#define TICK_SPCPB         50      // SPCPB检查: 50ms

// 时限定义 (cycles)
#define DEADLINE_INSTINCT  (10 * CYCLES_PER_MS)   // 10ms
#define DEADLINE_CONSENSUS (50 * CYCLES_PER_MS)   // 50ms

// λ边界
#define LAMBDA_THRESHOLD_DEFAULT    0.10f
#define LAMBDA_THRESHOLD_STRICT     0.05f

// SPCPB索引偏移
#define SPCPB_INDEX_OFFSET  100

/* ============================================================================
 * 状态
 * ============================================================================ */

static p6_state_t g_state;
static p6_stats_t g_stats;
static uint32_t g_start_time;
static uint8_t g_initialized = 0;

/* 临时变量 */
static int16_t g_pwm_left, g_pwm_right;
static float g_current_lambda;
static float g_current_delta;

/* ============================================================================
 * 外部函数声明 (在各模块实现)
 * ============================================================================ */

extern void v5_spcpb_init(void);
extern float v5_spcpb_lookup_safe(float weighted_sum);
extern void v5_spcpb_update_index(float delta);

/* ============================================================================
 * 核心调度
 * ============================================================================ */

/**
 * v6_p6_init - 初始化P6 MVP
 */
void v6_p6_init(void)
{
    if (g_initialized) return;
    
    g_start_time = HAL_GetTick();
    
    // 初始化各模块
    v5_lif_init();
    v5_instinct_init();
    v5_ekf_minimal_init();
    v5_llm_init();
    v5_metabolism_init();
    v5_control_output_init();
    v5_spcpb_init();
    v5_blackbox_init();
    v5_safety_init();
    v5_adaptor_init();  // 🆕 自适应偏置模块
    
    // 初始化P6状态
    memset(&g_state, 0, sizeof(g_state));
    memset(&g_stats, 0, sizeof(g_stats));
    
    // 初始化节点权重
    for (int i = 0; i < NODE_COUNT; i++) {
        g_state.node_active[i] = 1;
    }
    
    // 初始化SPCPB参数
    g_state.lambda_threshold = LAMBDA_THRESHOLD_DEFAULT;
    g_state.alpha = 1.0f;
    g_state.instinct_override = 0;
    g_stats.current_state = NOMINAL;
    
    g_initialized = 1;
    
    dashboard_trigger("P6: MVP Initialized v2.0");
}

/**
 * v6_p6_tick - P6主循环 (在SysTick中断中调用)
 *
 * @param now_ms: 当前时间 (ms)
 *
 * 集成安全补丁:
 * 1. 任务看门狗 (CPU占用率监测)
 * 2. 斜率限制 (PWM平滑输出)
 * 3. 心跳超时 (LLM指令超时保护)
 */
void v6_p6_tick(uint32_t now_ms)
{
    uint32_t start_cycle = DWT_Get();
    
    /* 🆕 补丁1: 任务看门狗开始计时 */
    v5_watchdog_tick_start();
    
    /* =============================================================
     * Layer 1: INSTINCT - 本能层 (硬实时, 1ms周期)
     * ============================================================= */
    
    v5_instinct_tick(now_ms);
    g_stats.instinct_executed++;
    
    /* =============================================================
     * Layer 2: CONSENSUS - 共识层 (软实时, 10ms周期)
     * ============================================================= */
    
    if ((now_ms % TICK_CONSENSUS) == 0) {
        uint32_t consensus_start = DWT_Get();
        
        /* ----- 2.1: LLM指令处理 ----- */
        v5_llm_tick(now_ms);
        
        /* ----- 2.2: 获取当前指令 ----- */
        LLM_Command_t cmd = v5_llm_get_current_command();
        
        /* ----- 2.3: EKF姿态融合 ----- */
        float ax, ay, az, gx, gy, gz;
        v5_sensor_read_raw(&ax, &ay, &az, &gx, &gy, &gz);
        
        float innovation = v5_ekf_step(ax, ay, az, gx, gy, gz, 0.001f);
        
        /* ----- 2.4: 计算λ (扰动度) ----- */
        g_current_lambda = innovation;  // EKF残差 = λ
        
        /* 🆕 2.5: Lambda Adaptor (每个周期调用) */
        float adaptive_delta = v5_adaptor_tick(g_current_lambda);
        
        /* 🆕 2.6: 计算动态δ (Adaptor + LLM指令) */
        float llm_delta = v5_llm_command_to_delta(cmd.stability);
        
        /* 优先使用自适应δ (如果已锁定), 否则使用LLM指令的δ */
        if (v5_adaptor_is_locked()) {
            g_current_delta = adaptive_delta;
        } else {
            g_current_delta = llm_delta;
        }
        
        /* ----- 2.7: 准共识迭代 ----- */
        float consensus_error = v5_quasi_consensus_step(
            g_state.consensus_values,
            g_state.node_active,
            g_current_lambda,
            g_current_delta
        );
        
        /* ----- 2.7: 生成控制输出 ----- */
        v5_control_output_compute(
            g_state.consensus_values,
            cmd.vec_x,
            cmd.vec_y,
            &g_pwm_left,
            &g_pwm_right
        );
        
        /* 🆕 补丁2: 斜率限制 (防止肌肉震颤) */
        int16_t pwm_limited_l = v5_slew_apply_left(g_pwm_left);
        int16_t pwm_limited_r = v5_slew_apply_right(g_pwm_right);
        
        /* 发送PWM (本能层没接管时) */
        if (!g_state.instinct_override) {
            v5_pwm_set(pwm_limited_l, pwm_limited_r);
        }
        
        /* ----- 2.9: 统计 ----- */
        uint32_t consensus_elapsed = DWT_Get() - consensus_start;
        g_stats.consensus_executed++;
        
        if (consensus_elapsed > DEADLINE_CONSENSUS) {
            g_stats.deadline_miss_consensus++;
        }
    }
    
    /* =============================================================
     * Layer 3: SPCPB - 安全监控 (50ms周期)
     * ============================================================= */
    
    if ((now_ms % TICK_SPCPB) == 0) {
        /* ----- 3.1: 计算加权和 ----- */
        float weighted_sum = v5_calculate_weighted_sum(
            g_state.node_active, NODE_WEIGHT, NODE_COUNT
        );
        
        /* ----- 3.2: SPCPB边界检查 ----- */
        float lambda_max = v5_spcpb_lookup_safe(weighted_sum);
        
        /* ----- 3.3: 更新索引偏移 ----- */
        v5_spcpb_update_index(g_current_delta);
        
        /* ----- 3.4: 边界判定 ----- */
        if (g_current_lambda > lambda_max * 1.5f) {
            /* 致命去同步! */
            v5_blackbox_last_gasp(
                g_current_lambda,
                0,  // rho
                v5_read_V_batt(),
                g_state.pitch,
                g_state.roll,
                0,
                g_stats.current_state,
                99,  // task ID
                g_state.node_active,
                lambda_max,
                weighted_sum,
                ERROR_FATAL_DESYNC
            );
            
            v5_enter_safe_mode();
        }
        else if (g_current_lambda > lambda_max) {
            /* 超过边界 */
            p6_handle_degradation(STRESSED);
        }
        else if (g_current_lambda < lambda_max * 0.5f) {
            /* 恢复 */
            if (g_stats.current_state != NOMINAL) {
                p6_handle_degradation(NOMINAL);
            }
        }
        
        /* ----- 3.5: 黑匣子快照 (可选) ----- */
        v5_blackbox_snapshot(
            g_current_lambda,
            v5_calculate_rho(g_current_lambda),
            v5_read_V_batt(),
            g_state.pitch,
            g_state.roll,
            0,
            g_stats.current_state,
            2,  // CONSENSUS task
            v5_get_cpu_load(),
            v5_get_temperature(),
            g_state.node_active,
            lambda_max,
            weighted_sum
        );
        
        g_stats.scpb_checks++;
    }
    
    /* =============================================================
     * 补丁3: 心跳超时检查
     * ============================================================= */
    
    /* 🆕 如果LLM心跳超时，使用IDLE指令 */
    if (v5_heartbeat_check(now_ms)) {
        /* 心跳超时，LLM可能离线 */
        dashboard_trigger("LLM heartbeat timeout - using IDLE");
    }
    
    /* =============================================================
     * 补丁1: 任务看门狗结束计时
     * ============================================================= */
    
    v5_watchdog_tick_end();
    
    /* 🆕 CPU过载报警 */
    if (v5_watchdog_check_alarm()) {
        dashboard_trigger("WARNING: CPU overload detected!");
    }
    
    /* =============================================================
     * 统计更新
     * ============================================================= */
    
    g_stats.tick_count++;
    g_stats.current_lambda = g_current_lambda;
}

/* ============================================================================
 * 降级处理
 * ============================================================================ */

/**
 * p6_handle_degradation - 处理状态机转换
 */
void p6_handle_degradation(p6_state_t new_state)
{
    if (g_stats.current_state == new_state) {
        return;
    }
    
    p6_state_t old_state = g_stats.current_state;
    g_stats.current_state = new_state;
    
    /* 状态转移日志 */
    dashboard_trigger_state_transition(old_state, new_state);
    
    /* 执行降级策略 */
    switch (new_state) {
        case NOMINAL:
            g_state.lambda_threshold = LAMBDA_THRESHOLD_DEFAULT;
            v5_metabolism_set_mode(METABOLISM_NORMAL);
            g_state.instinct_override = 0;
            break;
            
        case STRESSED:
            g_state.lambda_threshold = LAMBDA_THRESHOLD_STRICT;
            v5_metabolism_set_mode(METABOLISM_BOOST);
            break;
            
        case DEGRADED:
            g_state.lambda_threshold = LAMBDA_THRESHOLD_STRICT;
            v5_metabolism_set_mode(METABOLISM_BOOST);
            v5_topology_reconstruct();
            break;
            
        case REFLEX:
            g_state.lambda_threshold = 0;
            v5_metabolism_set_mode(METABOLISM_SLEEP);
            g_state.instinct_override = 1;
            v5_instinct_emergency();
            break;
    }
}

/**
 * v5_enter_safe_mode - 进入安全模式
 */
void v5_enter_safe_mode(void)
{
    /* 停止所有PWM */
    v5_pwm_set(0, 0);
    
    /* 切换到最低功耗 */
    v5_metabolism_set_mode(METABOLISM_SLEEP);
    
    /* 标记状态 */
    g_state.instinct_override = 1;
    g_stats.current_state = REFLEX;
}

/* ============================================================================
 * 辅助函数
 * ============================================================================ */

/**
 * v5_calculate_weighted_sum - 计算加权和
 */
float v5_calculate_weighted_sum(uint8_t *active, float *weights, int count)
{
    float sum = 0;
    for (int i = 0; i < count; i++) {
        if (active[i]) {
            sum += weights[i];
        }
    }
    return sum;
}

/**
 * v5_calculate_rho - 计算恢复力
 */
float v5_calculate_rho(float current_lambda)
{
    static float last_lambda = 0;
    float rho = -(current_lambda - last_lambda) / 0.001f;  // dt = 1ms
    last_lambda = current_lambda;
    return rho;
}

/**
 * v5_read_V_batt - 读取电池电压
 */
float v5_read_V_batt(void)
{
    /* TODO: 实现ADC读取 */
    return 12.0f;  // 默认12V
}

/**
 * v5_get_cpu_load - 获取CPU负载
 */
uint8_t v5_get_cpu_load(void)
{
    /* TODO: 实现CPU负载计算 */
    return 50;  // 默认50%
}

/**
 * v5_get_temperature - 获取温度
 */
int8_t v5_get_temperature(void)
{
    /* TODO: 实现温度读取 */
    return 25;  // 默认25°C
}

/**
 * v5_quasi_consensus_step - 准共识一步
 */
float v5_quasi_consensus_step(float *values, uint8_t *active,
                               float lambda, float delta)
{
    float max_diff = 0;
    
    /* 简单共识迭代 */
    for (int iter = 0; iter < QUASI_ITER_MAX; iter++) {
        float sum = 0;
        int count = 0;
        
        for (int i = 0; i < NODE_COUNT; i++) {
            if (active[i]) {
                sum += values[i];
                count++;
            }
        }
        
        if (count > 0) {
            float avg = sum / count;
            
            /* 更新每个节点 */
            for (int i = 0; i < NODE_COUNT; i++) {
                if (active[i]) {
                    float diff = fabsf(values[i] - avg);
                    values[i] = values[i] + 0.1f * (avg - values[i]);  // 0.1 = 融合系数
                    max_diff = fmaxf(max_diff, diff);
                }
            }
        }
    }
    
    return max_diff;
}

/**
 * v5_topology_reconstruct - 拓扑重构
 */
void v5_topology_reconstruct(void)
{
    /* 重新计算有效节点 */
    int active_count = 0;
    for (int i = 0; i < NODE_COUNT; i++) {
        if (g_state.node_active[i]) {
            active_count++;
        }
    }
    
    /* 如果节点太少，标记为危险 */
    if (active_count < NODE_COUNT / 2) {
        g_state.lambda_threshold = LAMBDA_THRESHOLD_STRICT;
    }
}

/* ============================================================================
 * 统计与调试
 * ============================================================================ */

/**
 * v6_p6_get_stats - 获取统计
 */
void v6_p6_get_stats(p6_stats_t *stats)
{
    memcpy(stats, &g_stats, sizeof(p6_stats_t));
}

/**
 * v6_p6_print_status - 打印状态
 */
void v6_p6_print_status(void)
{
    printf("\n[P6 MVP Status v2.0 + Lambda Adaptor]");
    printf("\n  Ticks: %lu", g_stats.tick_count);
    printf("\n  Instinct: %lu", g_stats.instinct_executed);
    printf("\n  Consensus: %lu", g_stats.consensus_executed);
    printf("\n  SPCPB Checks: %lu", g_stats.scpb_checks);
    printf("\n  Lambda: %.4f", g_current_lambda);
    printf("\n  Delta: %.4f", g_current_delta);
    printf("\n  State: %s", 
           g_stats.current_state == NOMINAL ? "NOMINAL" :
           g_stats.current_state == STRESSED ? "STRESSED" :
           g_stats.current_state == DEGRADED ? "DEGRADED" : "REFLEX");
    printf("\n  Deadline Miss: Instinct=%lu, Consensus=%lu",
           g_stats.deadline_miss_instinct,
           g_stats.deadline_miss_consensus);
    
    /* 🆕 Lambda Adaptor状态 */
    printf("\n");
    v5_adaptor_print_status();
}

/**
 * v6_p6_get_uptime - 获取运行时间
 */
uint32_t v6_p6_get_uptime(void)
{
    return HAL_GetTick() - g_start_time;
}

/* ============================================================================
 * 外部依赖接口
 * ============================================================================ */

/**
 * v5_sensor_read_raw - 读取原始传感器数据
 */
void v5_sensor_read_raw(float *ax, float *ay, float *az,
                        float *gx, float *gy, float *gz)
{
    /* TODO: 实现MPU6050读取 */
    *ax = 0; *ay = 0; *az = 1.0f;  // 默认静止
    *gx = 0; *gy = 0; *gz = 0;
}

/**
 * v5_llm_get_current_command - 获取当前LLM指令
 */
LLM_Command_t v5_llm_get_current_command(void)
{
    return v5_llm_get_default();
}

/**
 * dashboard_trigger - Dashboard触发
 */
void dashboard_trigger(const char *msg)
{
    /* TODO: 实现Dashboard发送 */
    (void)msg;
}

/**
 * dashboard_trigger_state_transition - 状态转移日志
 */
void dashboard_trigger_state_transition(p6_state_t old_state, 
                                         p6_state_t new_state)
{
    /* TODO: 实现状态转移日志 */
    (void)old_state;
    (void)new_state;
}

/* ============================================================================
 * 使用示例
 * ============================================================================ */

/*
 * // main.c
 *
 * #include "v5_p6_mvp.h"
 *
 * int main(void)
 * {
 *     HAL_Init();
 *     SystemClock_Config();
 *     DWT_Init();
 *
 *     // 初始化外设
 *     MX_GPIO_Init();
 *     MX_TIM_Init();
 *     MX_I2C1_Init();
 *     MX_UART_Init();
 *
 *     // 初始化P6 MVP
 *     v6_p6_init();
 *
 *     // 启动SysTick (1ms中断)
 *     HAL_SYSTICK_Config(SystemCoreClock / 1000);
 *     HAL_NVIC_SetPriority(SysTick_IRQn, 0, 0);
 *
 *     // 主循环
 *     while (1) {
 *         // 低优先级任务: LLM指令注入
 *         if (uart_has_command()) {
 *             LLM_Command_t cmd = uart_parse_command();
 *             v5_llm_push_command(cmd);
 *         }
 *
 *         // 可选: Dashboard状态查询
 *         if (need_status_report()) {
 *             v6_p6_print_status();
 *         }
 *     }
 * }
 *
 * // SysTick中断
 * void SysTick_Handler(void)
 * {
 *     v6_p6_tick(HAL_GetTick());
 *     HAL_IncTick();
 * }
 */

/*
 * // Python Dashboard解析
 *
 * class P6Dashboard:
 *     def parse_status(self, data):
 *         # TYPE=0x07: P6状态
 *         state = data[2]
 *         lambda_val = struct.unpack('f', data[3:7])[0]
 *         delta = struct.unpack('f', data[7:11])[0]
 *
 *         return {
 *             'state': ['NOMINAL', 'STRESSED', 'DEGRADED', 'REFLEX'][state],
 *             'lambda': lambda_val,
 *             'delta': delta
 *         }
 */

/*
 * // LLM指令示例
 *
 * // 精细操作
 * cmd = LLM_Command_t(
 *     vec_x=0.0,
 *     vec_y=0.0,
 *     stability=0.95,  # 紧耦合
 *     urgency=1
 * )
 *
 * // 探索模式
 * cmd = LLM_Command_t(
 *     vec_x=0.8,
 *     vec_y=0.0,
 *     stability=0.5,   # 松耦合
 *     urgency=2
 * )
 *
 * // 紧急停止
 * cmd = LLM_Command_t(
 *     vec_x=0.0,
 *     vec_y=0.0,
 *     stability=1.0,   # 最大稳定
 *     urgency=3
 * )
 */
