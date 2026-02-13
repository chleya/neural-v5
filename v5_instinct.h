/**
 * v5-P6 Instinct Layer 头文件
 */

#ifndef V5_INSTINCT_H
#define V5_INSTINCT_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量
 * ============================================================================ */

#define BALANCE_THRESHOLD     0.3f
#define FALL_THRESHOLD       0.6f

typedef enum {
    INSTINCT_NONE = 0,
    INSTINCT_BALANCE,
    INSTINCT_FALL_PROTECT,
    INSTINCT_EMERGENCY
} instinct_mode_t;

/* ============================================================================
 * 状态
 * ============================================================================ */

typedef struct {
    float pitch;
    float roll;
    int16_t pwm_left;
    int16_t pwm_right;
    instinct_mode_t mode;
    uint8_t fall_detected;
    uint32_t tick_count;
    uint32_t emergency_count;
} instinct_state_t;

/* ============================================================================
 * 函数
 * ============================================================================ */

void v5_instinct_init(void);
void v5_instinct_tick(uint32_t now_ms);
void v5_instinct_emergency(void);
void v5_instinct_get_state(instinct_state_t *state);

#ifdef __cplusplus
}
#endif

#endif // V5_INSTINCT_H
