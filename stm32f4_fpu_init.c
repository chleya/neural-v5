/**
 * STM32F4 FPU 初始化配置
 *
 * 文件: stm32f4_fpu_init.c
 * 版本: v1.0
 * 日期: 2026-02-11
 *
 * ============================================================================
 * 功能:
 *  1. 开启 FPU 硬件加速
 *  2. 配置系统时钟
 *  3. 启用 CMSIS-DSP
 * ============================================================================
 */

#include "stm32f4_fpu_init.h"
#include "stm32f4xx_hal.h"

/* ============================================================================
 * FPU 初始化
 * ============================================================================ */

/**
 * STM32F4_FPU_Init - 初始化 FPU 硬件
 *
 * @note: 必须在 main() 最开头调用
 *
 * 代码来自 ARM CMSIS 官方示例
 */
void STM32F4_FPU_Init(void)
{
#if (__FPU_PRESENT == 1) && (__FPU_USED == 1)
    /* 启用 FPU 协处理器 (CP10 和 CP11) */
    SCB->CPACR |= ((3UL << 10*2) | (3UL << 11*2));
#endif
    
    /* 清零 pending 中断 */
    SCB->ICSR |= SCB_ICSR_PENDSTCLR_Msk;
    
    /* 使能 usage fault */
    SCB->SHCSR |= SCB_SHCSR_USGFAULTENA_Msk;
}

/**
 * SystemClock_Config - 配置系统时钟
 *
 * 配置:
 *  - HCLK = 168MHz (APB1 = 42MHz, APB2 = 84MHz)
 *  - 使用 HSE (8MHz) PLL
 */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    
    /** 启用 HSE */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 336;  // 168MHz = 8MHz * 336 / 8
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;  // 168MHz / 2 = 84MHz
    RCC_OscInitStruct.PLL.PLLQ = 7;
    
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }
    
    /** 选择 PLL 作为系统时钟源 */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                  RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;  // HCLK = 168MHz
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;   // APB1 = 42MHz
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;   // APB2 = 84MHz
    
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK) {
        Error_Handler();
    }
}

/* ============================================================================
 * 性能计时 (用于测量推理耗时)
 * ============================================================================ */

#if defined(DWT_PERIOD_ENABLE)

volatile uint32_t g_dwt_cycles = 0;
volatile uint32_t g_dwt_inference_count = 0;

/**
 * DWT_Init - 初始化数据观察点 (用于周期测量)
 *
 * @note: Cortex-M 核心功能
 */
void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/**
 * DWT_Get - 获取周期数
 */
uint32_t DWT_Get(void)
{
    return DWT->CYCCNT;
}

/**
 * DWT_Reset - 重置周期计数
 */
void DWT_Reset(void)
{
    DWT->CYCCNT = 0;
}

#endif /* DWT_PERIOD_ENABLE */

/* ============================================================================
 * 错误处理
 * ============================================================================ */

void Error_Handler(void)
{
    while (1) {
        // 闪烁 LED 指示错误
        HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_12);
        HAL_Delay(100);
    }
}

#ifdef  USE_FULL_ASSERT

void assert_failed(uint8_t *file, uint32_t line)
{
    while (1) {}
}

#endif /* USE_FULL_ASSERT */

/* ============================================================================
 * 使用说明
 * ============================================================================ */

/**
 * @main.c 使用示例
 *
 * int main(void)
 * {
 *   // 1. 硬件抽象层初始化
 *   HAL_Init();
 *
 *   // 2. FPU 和系统时钟初始化 (必须最先!)
 *   STM32F4_FPU_Init();
 *   SystemClock_Config();
 *
 *   // 3. 其他初始化
 *   MX_GPIO_Init();
 *   MX_USART1_UART_Init();
 *   MX_TIM2_Init();
 *
 *   // 4. 初始化 Neural-v5
 *   neural_v5_init();
 *   neural_v5_init_weights();
 *
 *   // 5. 主循环
 *   while (1) {
 *       neural_v5_infer(&state, &control);
 *   }
 * }
 *
 */

/* ============================================================================
 * 编译配置
 * ============================================================================ */

/*
 * 在 STM32CubeMX 或 Keil 中添加以下宏定义:
 *
 * -D__FPU_PRESENT=1
 * -D__FPU_USED=1
 * -DARM_MATH_CM4
 * -D__CMSIS_GCC
 *
 * 在 CMakeLists.txt 中:
 *
 * target_compile_options(app PRIVATE
 *     -mfpu=fpv4-sp-d16
 *     -float-abi=hard
 * )
 */
