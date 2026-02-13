/**
 * neural_v5_weights_autogen.h - 自动生成的权重头文件
 *
 * 文件: neural_v5_weights_autogen.h
 * 版本: v2.1_P2_1_obstacle
 * 日期: 2026-02-11
 *
 * 警告: 此文件由 deploy.py 自动生成，请勿手动修改！
 */

#ifndef NEURAL_V5_WEIGHTS_AUTOGEN_H
#define NEURAL_V5_WEIGHTS_AUTOGEN_H

/* ===============================================================
 * 版本信息
 * =============================================================== */
#define NEURAL_V5_WEIGHT_VERSION "v2.1_P2_1_obstacle"
#define NEURAL_V5_WEIGHT_DATE "2026-02-11"

/* ===============================================================
 * 维度定义
 * =============================================================== */
#define NEURAL_INPUT_DIM 5
#define NEURAL_OUTPUT_DIM 2
#define NEURAL_WEIGHT_CNT 10

/* ===============================================================
 * 奖励权重 (P2: 含碰撞恐惧)
 * =============================================================== */
#define REWARD_RISK_WEIGHT     2.0f
#define REWARD_CONSENSUS_WEIGHT 1.0f
#define REWARD_JITTER_WEIGHT   0.5f
#define REWARD_OBSTACLE_WEIGHT 1.5f

/* ===============================================================
 * 权重矩阵 (5x2 = 10个权重)
 *
 * 索引映射:
 *   W[0] = sensor_variance -> lr
 *   W[1] = sensor_variance -> entropy
 *   W[2] = fall_risk -> lr
 *   W[3] = fall_risk -> entropy
 *   W[4] = consensus -> lr
 *   W[5] = consensus -> entropy
 *   W[6] = balance -> lr
 *   W[7] = balance -> entropy
 *   W[8] = obstacle -> lr (P2.1: 避障本能)
 *   W[9] = obstacle -> entropy (P2.1: 避障本能)
 * =============================================================== */

static const float g_neural_weights[NEURAL_WEIGHT_CNT] = {
     0.0f,  // [ 0] sensor_variance -> lr
     0.0f,  // [ 1] sensor_variance -> entropy
     0.5f,  // [ 2] fall_risk -> lr
     0.3f,  // [ 3] fall_risk -> entropy
     0.0f,  // [ 4] consensus -> lr
     0.8f,  // [ 5] consensus -> entropy
     0.0f,  // [ 6] balance -> lr
     0.0f,  // [ 7] balance -> entropy
    -0.5f,  // [ 8] obstacle -> lr (P2.1: 避障本能)
     0.8f,  // [ 9] obstacle -> entropy (P2.1: 避障本能)
};

/* ===============================================================
 * 偏置向量
 * =============================================================== */

static const float g_neural_bias[NEURAL_OUTPUT_DIM] = {
     0.0f,  // [0] lr偏置
     0.0f,  // [1] entropy偏置
};

/* ===============================================================
 * 便捷宏
 * =============================================================== */

// 避障本能权重 (P2.1)
#define W_OBSTACLE_LR  (g_neural_weights[8])   // -0.5f
#define W_OBSTACLE_ENT (g_neural_weights[9])   //  0.8f

// 学习率/熵范围
#define LR_MIN     0.5f
#define LR_MAX     2.0f
#define ENT_MIN    0.5f
#define ENT_MAX    2.0f

#endif // NEURAL_V5_WEIGHTS_AUTOGEN_H
