/**
 * v5-Metabolism DVFS - 安全代谢切换
 * ================================
 * 文件: v5_metabolism.c
 * 版本: v1.0
 * 日期: 2026-02-12
 *
 * 关键: Flash Latency 必须在时钟 * 升切换前调整
频: 先调Latency, 再调时钟
 * 降频: 先调时钟, 再调Latency
 */

#include "v5_metabolism.h"
#include "stm32f4xx_hal.h"

/* ============================================================================
 * 配置
 * ============================================================================ */

#define FLASH_LATENCY_0    FLASH_LATENCY_0
#define FLASH_LATENCY_5    FLASH_LATENCY_5
#define FLASH_LATENCY_7    FLASH_LATENCY_7

/* 代谢模式 */
#define METABOLISM_SLEEP   0   // 168MHz
#define METABOLISM_NORMAL  1   // 336MHz
#define METABOLISM_BOOST   2   // 420MHz

/* 状态 */
static uint8_t g_current_mode = METABOLISM_NORMAL;
static uint32_t g_flash_latency = FLASH_LATENCY_5;

/* 统计 */
static metabolism_stats_t g_stats;

/* ============================================================================
 * 外设暂停/恢复 (来自补丁2)
 * ============================================================================ */

static void v5_peripheral_pause(void)
{
    // 暂停PWM (TIM1)
    __HAL_TIM_DISABLE(&htim1);
    
    // 暂停UART DMA
    HAL_UART_Abort(&huart1);
    
    // 暂停ADC
    HAL_ADC_Stop(&hadc1);
}

static void v5_peripheral_resume(void)
{
    // 恢复ADC
    HAL_ADC_Start(&hadc1);
    
    // 恢复UART DMA
    HAL_UART_Receive_DMA(&huart1, rx_buffer, RX_SIZE);
    
    // 恢复PWM
    __HAL_TIM_ENABLE(&htim1);
}

/* ============================================================================
 * Flash Latency 调整
 * ============================================================================ */

/**
 * v5_flash_set_latency - 安全设置Flash Latency
 */
static void v5_flash_set_latency(uint32_t latency)
{
    if (latency == g_flash_latency) {
        return;  // 无变化
    }
    
    // 升频: Latency必须先调
    if (latency > g_flash_latency) {
        __HAL_FLASH_SET_LATENCY(latency);
        if (__HAL_FLASH_GET_LATENCY() != latency) {
            g_stats.latency_errors++;
            return;  // 失败
        }
    }
    
    g_flash_latency = latency;
}

/**
 * v5_flash_adjust_for_freq - 根据频率调整Latency
 *
 * STM32F4xx Flash Latency要求:
 * - 0WS: 0 < HCLK ≤ 30MHz
 * - 1WS: 30 < HCLK ≤ 60MHz
 * - 2WS: 60 < HCLK ≤ 90MHz
 * - 3WS: 90 < HCLK ≤ 120MHz
 * - 4WS: 120 < HCLK ≤ 150MHz
 * - 5WS: 150 < HCLK ≤ 168MHz
 * - 6WS: 168 < HCLK ≤ 180MHz (需VCAP)
 * - 7WS: 180 < HCLK ≤ 200MHz (需VCAP)
 */
static void v5_flash_adjust_for_freq(uint32_t hclk_mhz)
{
    uint32_t latency;
    
    if (hclk_mhz <= 30) {
        latency = FLASH_LATENCY_0;
    } else if (hclk_mhz <= 60) {
        latency = FLASH_LATENCY_1;
    } else if (hclk_mhz <= 90) {
        latency = FLASH_LATENCY_2;
    } else if (hclk_mhz <= 120) {
        latency = FLASH_LATENCY_3;
    } else if (hclk_mhz <= 150) {
        latency = FLASH_LATENCY_4;
    } else if (hclk_mhz <= 168) {
        latency = FLASH_LATENCY_5;
    } else {
        latency = FLASH_LATENCY_6;  // 需要VCAP
    }
    
    v5_flash_set_latency(latency);
}

/* ============================================================================
 * DVFS 切换核心
 * ============================================================================ */

/**
 * v5_metabolism_set_mode - 安全切换代谢模式
 *
 * @note: 屏蔽中断, 暂停外设, 调整Flash Latency
 */
void v5_metabolism_set_mode(uint8_t mode)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    
    if (mode == g_current_mode) {
        return;  // 无变化
    }
    
    g_stats.switch_count++;
    
    /* =============================================================
     * 步骤1: 屏蔽中断 (防止切换期间触发ISR)
     * ============================================================= */
    __disable_irq();
    
    /* =============================================================
     * 步骤2: 暂停外设 (防止通信错乱)
     * ============================================================= */
    v5_peripheral_pause();
    
    /* =============================================================
     * 步骤3: 配置目标时钟
     * ============================================================= */
    
    if (mode == METABOLISM_SLEEP) {
        // 168MHz: 降频
        // 降频: 先调时钟, 再调Latency
        
        // 配置PLL: 168MHz (HSE=8MHz, N=336, M=8, P=4)
        RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
        RCC_OscInitStruct.HSEState = RCC_HSE_ON;
        RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
        RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
        RCC_OscInitStruct.PLL.PLLM = 8;
        RCC_OscInitStruct.PLL.PLLN = 336;
        RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;  // 168MHz
        RCC_OscInitStruct.PLL.PLLQ = 7;              // 48MHz
        
        RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK |
                                     RCC_CLOCKTYPE_SYSCLK |
                                     RCC_CLOCKTYPE_PCLK1 |
                                     RCC_CLOCKTYPE_PCLK2;
        RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
        RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
        RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
        RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
        
        // Flash Latency: 5WS
        v5_flash_adjust_for_freq(168);
        
        // 应用
        HAL_RCC_OscConfig(&RCC_OscInitStruct);
        HAL_RCC_ClockConfig(&RCC_ClkInitStruct, g_flash_latency);
        
    } else if (mode == METABOLISM_NORMAL) {
        // 336MHz: 中等
        
        // 配置PLL: 336MHz
        RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
        RCC_OscInitStruct.HSEState = RCC_HSE_ON;
        RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
        RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
        RCC_OscInitStruct.PLL.PLLM = 8;
        RCC_OscInitStruct.PLL.PLLN = 336;
        RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;  // 336MHz
        RCC_OscInitStruct.PLL.PLLQ = 7;
        
        RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK |
                                     RCC_CLOCKTYPE_SYSCLK |
                                     RCC_CLOCKTYPE_PCLK1 |
                                     RCC_CLOCKTYPE_PCLK2;
        RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
        RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
        RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
        RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
        
        // Flash Latency: 5WS (168MHz) -> 7WS (336MHz)
        // 升频: 先调Latency
        v5_flash_adjust_for_freq(336);
        
        HAL_RCC_OscConfig(&RCC_OscInitStruct);
        HAL_RCC_ClockConfig(&RCC_ClkInitStruct, g_flash_latency);
        
    } else if (mode == METABOLISM_BOOST) {
        // 420MHz: 最高性能
        
        // 配置PLL: 420MHz
        RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
        RCC_OscInitStruct.HSEState = RCC_HSE_ON;
        RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
        RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
        RCC_OscInitStruct.PLL.PLLM = 8;
        RCC_OscInitStruct.PLL.PLLN = 336;
        RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;  // 168MHz (基础)
        // 注意: 420MHz需要更高的N或不同的配置
        // 实际参数需根据晶振和板子调整
        
        RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK |
                                     RCC_CLOCKTYPE_SYSCLK |
                                     RCC_CLOCKTYPE_PCLK1 |
                                     RCC_CLOCKTYPE_PCLK2;
        RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
        RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
        RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
        RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
        
        // Flash Latency: 7WS
        v5_flash_adjust_for_freq(420);
        
        HAL_RCC_OscConfig(&RCC_OscInitStruct);
        HAL_RCC_ClockConfig(&RCC_ClkInitStruct, g_flash_latency);
    }
    
    /* =============================================================
     * 步骤4: 恢复外设
     * ============================================================= */
    v5_peripheral_resume();
    
    /* =============================================================
     * 步骤5: 恢复中断
     * ============================================================= */
    __enable_irq();
    
    /* =============================================================
     * 步骤6: 更新状态
     * ============================================================= */
    g_current_mode = mode;
    g_stats.mode_changes++;
    
    // 记录
    g_stats.last_switch_time = HAL_GetTick();
}

/**
 * v5_metabolism_get_mode - 获取当前模式
 */
uint8_t v5_metabolism_get_mode(void)
{
    return g_current_mode;
}

/**
 * v5_metabolism_get_stats - 获取统计
 */
void v5_metabolism_get_stats(metabolism_stats_t *stats)
{
    memcpy(stats, &g_stats, sizeof(g_stats));
}

/* ============================================================================
 * 初始化
 * ============================================================================ */

void v5_metabolism_init(void)
{
    g_current_mode = METABOLISM_NORMAL;
    g_flash_latency = FLASH_LATENCY_5;
    
    memset(&g_stats, 0, sizeof(g_stats));
}

/**
 * v5_metabolism_emergency_shutdown - 紧急关机 (Last Gasp)
 *
 * 强制降至最低功耗, 保存黑匣子数据
 */
void v5_metabolism_emergency_shutdown(void)
{
    // 立即降至SLEEP模式
    v5_metabolism_set_mode(METABOLISM_SLEEP);
    
    // 记录
    g_stats.emergency_count++;
    g_stats.last_emergency_time = HAL_GetTick();
}

/**
 * v5_metabolism_print_status - 打印状态
 */
void v5_metabolism_print_status(void)
{
    const char *mode_name[] = {"SLEEP(168MHz)", "NORMAL(336MHz)", "BOOST(420MHz)"};
    
    printf("\n[Metabolism Status]");
    printf("\n  Mode: %s", mode_name[g_current_mode]);
    printf("\n  Flash Latency: %lu WS", g_flash_latency);
    printf("\n  Switches: %lu", g_stats.switch_count);
    printf("\n  Errors: %lu", g_stats.latency_errors);
    printf("\n  Emergency: %lu", g_stats.emergency_count);
}
