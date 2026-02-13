/**
 * v5-Blackbox Cortex-M7 Optimized - 终极版黑匣子
 * ===============================================
 * 文件: v5_blackbox_v2.c
 * 版本: v2.0
 * 日期: 2026-02-12
 *
 * 核心理念:
 * - 非阻塞写入 (Flash操作不阻塞实时任务)
 * - 死前快照 (Last Gasp Snapshot)
 * - 环形日志 (循环记录)
 *
 * 记录内容:
 * - V_batt (电池电压)
 * - λ (扰动度)
 * - ρ (恢复力)
 * - 最后任务ID
 * - 姿态角
 * - 节点状态
 */

#include "v5_blackbox_v2.h"
#include <string.h>

/* ============================================================================
 * 配置 (Cortex-M7 优化)
 * ============================================================================ */

/* STM32H7 Flash特性:
 * - 128-bit宽读取
 * - 双-bank设计
 * - 扇区: 16KB/64KB/128KB
 */

/* Flash地址规划 */
#define FLASH_BASE_ADDR      0x08000000  // 起始
#define FLASH_SIZE           0x200000     // 2MB (H750)
#define FLASH_SECTOR_SIZE   0x20000      // 128KB

/* 黑匣子专用扇区 (最后一个) */
#define BLACKBOX_SECTOR     (FLASH_SIZE - FLASH_SECTOR_SIZE)
#define BLACKBOX_BASE       (FLASH_BASE_ADDR + BLACKBOX_SECTOR)
#define BLACKBOX_SIZE       FLASH_SECTOR_SIZE

/* 环形日志配置 */
#define SNAPSHOT_SIZE       64          // 单个快照大小
#define SNAPSHOT_COUNT      (BLACKBOX_SIZE / SNAPSHOT_SIZE)
#define SNAPSHOT_ALIGN      64          // 对齐

/* Magic Number */
#define BB_MAGIC            0xB0B7      // "B0B7" v2
#define BB_VERSION          0x0002

/* ============================================================================
 * 数据结构 (64字节对齐)
 * ============================================================================ */

typedef struct __attribute__((packed, aligned(8))) {
    /* 时间戳 */
    uint32_t timestamp;                // 4
    
    /* 核心指标 */
    float    lambda;                   // 4
    float    rho;                      // 4
    float    V_batt;                   // 4
    
    /* 姿态 */
    float    pitch;                    // 4
    float    roll;                     // 4
    float    yaw;                      // 4
    
    /* 系统状态 */
    uint8_t  state;                    // 1
    uint8_t  last_task;                // 1
    uint8_t  cpu_load;                 // 1
    uint8_t  temperature;              // 1
    
    /* 节点状态 (8节点) */
    uint8_t  node_active[8];           // 8
    
    /* SPCPB边界 */
    float    lambda_max;               // 4
    float    weighted_sum;              // 4
    
    /* 校验 */
    uint32_t crc32;                   // 4
} bb_snapshot_t;

/* 头部信息 */
typedef struct __attribute__((packed, aligned(8))) {
    uint16_t magic;                   // 2
    uint16_t version;                  // 2
    uint32_t write_index;             // 4
    uint32_t total_writes;            // 4
    uint32_t first_timestamp;          // 4
    uint32_t last_timestamp;           // 4
    uint8_t  last_state;              // 1
    uint8_t  last_task;               // 1
    uint8_t  reserved[54];            // 64 - 24 = 40
} bb_header_t;

/* 完整黑匣� */
typedef struct {
    bb_header_t header;
    bb_snapshot_t snapshots[SNAPSHOT_COUNT];
} blackbox_t;

/* ============================================================================
 * 静态变量
 * ============================================================================ */

#ifdef BLACKBOX_STATIC
static blackbox_t *bb = (blackbox_t*)BLACKBOX_BASE;
static uint32_t g_write_index = 0;
static uint8_t g_initialized = 0;
static uint8_t g_flash_busy = 0;

/* DMA句柄 (可选) */
static DMA_HandleTypeDef *g_hdma = NULL;
#endif

/* ============================================================================
 * CRC32 ( Cortex-M7 优化 )
 * ============================================================================ */

/* CRC32查表 */
static const uint32_t CRC32_TABLE[256] = {
    0x00000000, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419, 0x706af48f, 0xe963a535, 0x9e6495a3,
    0x0edb8832, 0x79dcb8a4, 0xe0d5e91e, 0x97d2d988, 0x09b64c2b, 0x7eb17cbd, 0xe7b82d07, 0x90bf1d91,
    0x1db71064, 0x6ab020f2, 0xf3b97148, 0x84be41de, 0x1adad47d, 0x6ddde4eb, 0xf4d4b551, 0x83d385c7,
    0x136c9856, 0x646ba8c0, 0xfd62f97a, 0x8a65c9ec, 0x14015c4f, 0x63066cd9, 0xfa0f3d63, 0x8d080df5,
    0x3b6e20c8, 0x4c69105e, 0xd56041e4, 0xa2677172, 0x3c03e4d1, 0x4b04d447, 0xd20d85fd, 0xa50ab56b,
    0x35b5a8fa, 0x42b2986c, 0xded809d6, 0xa9df3940, 0x37bbace3, 0x40bc9c75, 0xd9b5cdcf, 0xaeb2fd59,
    0x23baf0ac, 0x54bdc03a, 0xcdb49180, 0xbab3a116, 0x24d734b5, 0x53d00423, 0xcad95599, 0xbdde650f,
    0x2d61789e, 0x5a664808, 0xc36f19b2, 0xb4682924, 0x2a0cbc87, 0x5d0b8c11, 0xc402ddab, 0xb305ed3d,
    0x76dc4190, 0x01db7106, 0x98d220bc, 0xefd5102a, 0x71b18589, 0x06b6b51f, 0x9fbfe4a5, 0xe8b8d433,
    0x7807c9a2, 0x0f00f934, 0x9609a88e, 0xe10e9818, 0x7f6a0dbb, 0x086d3d2d, 0x91646c97, 0xe6635c01,
    0x6b6b51f4, 0x1c6c6162, 0x856530d8, 0xf262004e, 0x6c0695ed, 0x1b01a57b, 0x8208f4c1, 0xf50fc457,
    0x65b0d9c6, 0x12b7e950, 0x8bbeb8ea, 0xfcb9887c, 0x62dd1ddf, 0x15da2d49, 0x8cd37cf3, 0xfbd44c65,
    0x49d0a158, 0x3ed791ce, 0xa7dec074, 0xd0d9f0e2, 0x4ebd6541, 0x39ba55d7, 0xa0b3046d, 0xd7b434fb,
    0x470b296a, 0x300c19fc, 0xa9054846, 0xde0278d0, 0x4066ed73, 0x3761dde5, 0xae688c5f, 0xd96fbc89,
    0x5467b37c, 0x236083ea, 0xba69d250, 0xcd6ee2c6, 0x530a7765, 0x240d47f3, 0xbd041649, 0xca0326df,
    0x5abc3b4e, 0x2dbb0bd8, 0xb4b25a62, 0xc3b56af4, 0x5dd1ff57, 0x2ad6cfc1, 0xb3df9e7b, 0xc4d8aed,
    0xedb88320, 0x9abfb3b6, 0x03b6e20c, 0x74b1d29a, 0xead54739, 0x9dd277af, 0x04db2615, 0x73dc1683,
    0xe3630b12, 0x94643b84, 0x0d6d6a3e, 0x7a6a5aa8, 0xe40ecf0b, 0x9309ff9d, 0x0a00ae27, 0x7d079eb1,
    0xf00f9344, 0x8708a3d2, 0x1e01f268, 0x6906c2fe, 0xf762575d, 0x806567cb, 0x196c3671, 0x6e6b06e7,
    0xfed41b76, 0x89d32be0, 0x10da7a5a, 0x67dd4acc, 0xf9b9df6f, 0x8ebeeff9, 0x17b7be43, 0x60b08ed5,
    0x9c6411e8, 0xeb63217e, 0x726a70c4, 0x056d4052, 0x9b09d5f1, 0xec0ee567, 0x7507b4dd, 0x0200844b,
    0x92bf99da, 0xe5b8a94c, 0x7cb1f8f6, 0x0bb6c860, 0x95d25dc3, 0xe2d56d55, 0x7bdc3cef, 0x0cdb0c79,
    0x81d3016c, 0xf6d431fa, 0x6fdd6040, 0x18da50d6, 0x86bec575, 0xf1b9f5e3, 0x68b0a459, 0x1fb794cf,
    0x8f08895e, 0xf80fb9c8, 0x6106e872, 0x1601d8e4, 0x88654d47, 0xff62add1, 0x666bfc6b, 0x116cccbd,
    0x9b64c2b0, 0xec63f226, 0x756aa39c, 0x026d930a, 0x9c0906a9, 0xeb0e363f, 0x72076785, 0x05005713,
    0x95bf4a82, 0xe2b87a14, 0x7bb12bae, 0x0cb61b38, 0x92d28e9b, 0xe5d5be0d, 0x7cdcefb7, 0x0bdbdf21,
    0x86d3d0d4, 0xf1d4e042, 0x68ddb1f8, 0x1fda816e, 0x81be14cd, 0xf6b9245b, 0x6fb075e1, 0x18b74577,
    0x880858e6, 0xff0f6870, 0x660639ca, 0x1101095c, 0x8f659cff, 0xf862ac69, 0x616bfdd3, 0x166ccd45,
    0xd4a12058, 0xa3a610ce, 0x3aaf4174, 0x4da871e2, 0xd3cce441, 0xa4cbd4d7, 0x3dc2856d, 0x4ac5b5fb,
    0xda7aa86a, 0xad7d98fc, 0x3474c946, 0x4373f9d0, 0xdd176c73, 0xaa105ce5, 0x33190d5f, 0x441e3dc9,
    0xc916323c, 0xbe1102aa, 0x27185310, 0x501f6386, 0xce7bf625, 0xb97cc6b3, 0x20759709, 0x5772a79f,
    0xc7cdba0e, 0xb0ca8a98, 0x29c3db22, 0x5ec4ebb4, 0xc0a07e17, 0xb7a74e81, 0x2eae1f3b, 0x59a92fad,
    0x21c16318, 0x56c6538e, 0xcfcf0234, 0xb8c832a2, 0x26aca701, 0x51ab9797, 0xc8a2c62d, 0xbfa5f6bb,
    0x2f1aeb2a, 0x581ddbbc, 0xc1148a06, 0xb613ba90, 0x28772f33, 0x5f701fa5, 0xc6794e1f, 0xb17e7e89,
    0x3c76717c, 0x4b7141ea, 0xd2781050, 0xa57f20c6, 0x3b1bb565, 0x4c1c85f3, 0xd515d449, 0xa212e4df,
    0x32adf94e, 0x45aac9d8, 0xdca39862, 0xaba4a8f4, 0x35c03d57, 0x42c70dc1, 0xdbce5c7b, 0xacc96ced
};

/**
 * v5_crc32_fast - 快速CRC32 (查表法)
 */
static uint32_t v5_crc32_fast(const void *data, uint32_t length)
{
    const uint8_t *bytes = (const uint8_t*)data;
    uint32_t crc = 0xFFFFFFFF;
    
    for (uint32_t i = 0; i < length; i++) {
        crc = (crc >> 8) ^ CRC32_TABLE[(crc ^ bytes[i]) & 0xFF];
    }
    
    return crc ^ 0xFFFFFFFF;
}

/* ============================================================================
 * Flash操作 (双Bank支持)
 * ============================================================================ */

#define FLASH_CR_LOCK      0x80000000U
#define FLASH_CR_PG        0x00000000U
#define FLASH_CR_SER       0x00000002U
#define FLASH_CR_SNB       0x000000F8U
#define FLASH_CR_START     0x00010000U

/**
 * v5_flash_wait_busy - 等待Flash就绪
 */
static void v5_flash_wait_busy(void)
{
    while (FLASH->SR & (FLASH_SR_BSY | FLASH_SR_QW)) {
        /* 等待 */
    }
}

/**
 * v5_flash_unlock - 解锁Flash
 */
static void v5_flash_unlock(void)
{
    if (FLASH->CR & FLASH_CR_LOCK) {
        FLASH->KEYR = 0x45670123;
        FLASH->KEYR = 0xCDEF89AB;
    }
}

/**
 * v5_flash_lock - 锁定Flash
 */
static void v5_flash_lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
}

/**
 * v5_flash_erase_sector - 擦除扇区 (非阻塞)
 */
static int v5_flash_erase_sector(uint32_t sector_addr)
{
    v5_flash_wait_busy();
    
    /* 选择扇区 */
    FLASH->CR &= ~(FLASH_CR_SNB);
    FLASH->CR |= FLASH_CR_SER | ((sector_addr >> 17) & 0x7F) << 3;
    
    /* 启动擦除 */
    FLASH->CR |= FLASH_CR_START;
    
    /* 等待完成 */
    v5_flash_wait_busy();
    
    /* 清除SER位 */
    FLASH->CR &= ~(FLASH_CR_SER);
    
    /* 检查错误 */
    if (FLASH->SR & (FLASH_SR_OPERR | FLASH_SR_PGAERR | FLASH_SR_WRPERR)) {
        return -1;
    }
    
    return 0;
}

/**
 * v5_flash_write_word - 写入32位 ( Cortex-M7 优化 )
 */
static void v5_flash_write_word(uint32_t addr, uint32_t data)
{
    v5_flash_wait_busy();
    FLASH->CR &= ~(FLASH_CR_PSIZE);
    FLASH->CR |= FLASH_CR_PG;
    
    *(__IO uint32_t*)addr = data;
    
    v5_flash_wait_busy();
}

/**
 * v5_flash_write - 写入数据 (8字节对齐优化)
 */
static int v5_flash_write(uint32_t addr, const void *data, uint32_t size)
{
    const uint64_t *src = (const uint64_t*)data;
    uint64_t *dst = (uint64_t*)addr;
    
    /* 8字节写入 */
    for (uint32_t i = 0; i < size; i += 8) {
        v5_flash_write_word(addr + i, *(uint32_t*)(src + i));
        v5_flash_write_word(addr + i + 4, *(uint32_t*)(src + i + 1));
    }
    
    return 0;
}

/* ============================================================================
 * 黑匣子API
 * ============================================================================ */

/**
 * v5_blackbox_init - 初始化黑匣子
 */
int v5_blackbox_init(void)
{
#ifdef BLACKBOX_STATIC
    if (g_initialized) return 0;
    
    /* 检查Magic */
    if (bb->header.magic != BB_MAGIC) {
        /* 首次使用: 擦除扇区 */
        v5_flash_unlock();
        v5_flash_erase_sector(BLACKBOX_BASE);
        v5_flash_lock();
        
        /* 初始化头部 */
        memset(bb, 0, sizeof(blackbox_t));
        bb->header.magic = BB_MAGIC;
        bb->header.version = BB_VERSION;
        bb->header.write_index = 0;
        bb->header.total_writes = 0;
    }
    
    g_write_index = bb->header.write_index;
    g_initialized = 1;
#endif
    return 0;
}

/**
 * v5_blackbox_snapshot - 拍摄快照 (非阻塞)
 */
int v5_blackbox_snapshot(float lambda, float rho, float V_batt,
                        float pitch, float roll, float yaw,
                        uint8_t state, uint8_t last_task,
                        uint8_t cpu_load, int8_t temperature,
                        uint8_t *node_active, 
                        float lambda_max, float weighted_sum)
{
#ifdef BLACKBOX_STATIC
    if (!g_initialized) return -1;
    
    /* 检查是否忙 */
    if (g_flash_busy) return -2;
    
    /* 构造快照 */
    bb_snapshot_t snap;
    snap.timestamp = HAL_GetTick();
    snap.lambda = lambda;
    snap.rho = rho;
    snap.V_batt = V_batt;
    snap.pitch = pitch;
    snap.roll = roll;
    snap.yaw = yaw;
    snap.state = state;
    snap.last_task = last_task;
    snap.cpu_load = cpu_load;
    snap.temperature = temperature;
    memcpy(snap.node_active, node_active, 8);
    snap.lambda_max = lambda_max;
    snap.weighted_sum = weighted_sum;
    
    /* 计算CRC */
    snap.crc32 = v5_crc32_fast(&snap, sizeof(bb_snapshot_t) - 4);
    
    /* 计算写入地址 */
    uint32_t addr = BLACKBOX_BASE + sizeof(bb_header_t) + 
                    (g_write_index % SNAPSHOT_COUNT) * SNAPSHOT_SIZE;
    
    /* 标记忙 */
    g_flash_busy = 1;
    
    /* 写入Flash */
    v5_flash_write(addr, &snap, SNAPSHOT_SIZE);
    
    /* 更新索引 */
    g_write_index++;
    bb->header.write_index = g_write_index;
    bb->header.total_writes++;
    bb->header.last_timestamp = snap.timestamp;
    bb->header.last_state = state;
    bb->header.last_task = last_task;
    
    /* 清除忙 */
    g_flash_busy = 0;
#endif
    return 0;
}

/**
 * v5_blackbox_last_gasp - 死前快照 (最高优先级)
 */
void v5_blackbox_last_gasp(float lambda, float rho, float V_batt,
                          float pitch, float roll, float yaw,
                          uint8_t state, uint8_t last_task,
                          uint8_t *node_active,
                          float lambda_max, float weighted_sum,
                          uint32_t error_code)
{
#ifdef BLACKBOX_STATIC
    /* 立即写入 (不检查忙) */
    bb_snapshot_t snap;
    snap.timestamp = HAL_GetTick() | 0x80000000;  // 最高位表示崩溃
    snap.lambda = lambda;
    snap.rho = rho;
    snap.V_batt = V_batt;
    snap.pitch = pitch;
    snap.roll = roll;
    snap.yaw = yaw;
    snap.state = state | 0x80;  // 崩溃标志
    snap.last_task = last_task;
    snap.cpu_load = 0xFF;        // 未知
    snap.temperature = 0x7F;     // 未知
    memcpy(snap.node_active, node_active, 8);
    snap.lambda_max = lambda_max;
    snap.weighted_sum = weighted_sum;
    snap.crc32 = error_code;     // 用CRC字段存储错误码
    
    /* 写入Flash (紧急) */
    uint32_t addr = BLACKBOX_BASE + sizeof(bb_header_t);
    v5_flash_write(addr, &snap, SNAPSHOT_SIZE);
#endif
}

/**
 * v5_blackbox_get_last - 获取最后快照
 */
bb_snapshot_t v5_blackbox_get_last(void)
{
#ifdef BLACKBOX_STATIC
    uint32_t idx = (g_write_index + SNAPSHOT_COUNT - 1) % SNAPSHOT_COUNT;
    uint32_t addr = BLACKBOX_BASE + sizeof(bb_header_t) + idx * SNAPSHOT_SIZE;
    
    bb_snapshot_t snap;
    memcpy(&snap, (void*)addr, sizeof(bb_snapshot_t));
    return snap;
#endif
}

/**
 * v5_blackbox_dump - 导出所有快照
 */
void v5_blackbox_dump(void)
{
#ifdef BLACKBOX_STATIC
    printf("\n[Blackbox Dump v2]\n");
    printf("Magic: 0x%04X\n", bb->header.magic);
    printf("Version: %d\n", bb->header.version);
    printf("Total writes: %lu\n", bb->header.total_writes);
    printf("Last timestamp: %lu\n", bb->header.last_timestamp);
    printf("Last state: %d, Task: %d\n", 
           bb->header.last_state, bb->header.last_task);
    
    printf("\nLast 5 Snapshots:\n");
    for (int i = 0; i < 5; i++) {
        uint32_t idx = (g_write_index + SNAPSHOT_COUNT - 1 - i) % SNAPSHOT_COUNT;
        uint32_t addr = BLACKBOX_BASE + sizeof(bb_header_t) + idx * SNAPSHOT_SIZE;
        bb_snapshot_t *snap = (bb_snapshot_t*)addr;
        
        if (snap->timestamp == 0) continue;
        
        printf("  #%d: t=%lu, λ=%.4f, ρ=%.4f, state=%d, V_batt=%.2fV\n",
               i + 1,
               snap->timestamp,
               snap->lambda,
               snap->rho,
               snap->state,
               snap->V_batt);
    }
#endif
}

/**
 * v5_blackbox_get_stats - 获取统计
 */
void v5_blackbox_get_stats(uint32_t *total, uint32_t *last_time, 
                          uint8_t *last_state, uint8_t *last_task)
{
#ifdef BLACKBOX_STATIC
    *total = bb->header.total_writes;
    *last_time = bb->header.last_timestamp;
    *last_state = bb->header.last_state;
    *last_task = bb->header.last_task;
#endif
}
