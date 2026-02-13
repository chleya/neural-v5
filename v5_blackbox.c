/**
 * v5-Blackbox - Flash黑匣子
 * ========================
 * 文件: v5_blackbox.c
 * 版本: v1.0
 * 日期: 2026-02-12
 *
 * 功能: 记录系统崩溃前的最后状态
 * 预留: Flash最后一个扇区 (通常64KB或128KB)
 *
 * 记录内容:
 * - 最后5个lambda值
 * - 触发崩溃的节点ID
 * - 最终状态机状态
 * - 时间戳
 */

#include "v5_blackbox.h"
#include <string.h>

/* ============================================================================
 * 配置
 * ============================================================================ */

/* STM32F4 Flash扇区大小 */
#define FLASH_SECTOR_SIZE     0x20000    // 128KB
#define FLASH_LAST_SECTOR    FLASH_SECTOR_23  // 最后一个扇区

/* 黑匣子Flash地址 (最后一个扇区的末尾) */
#define BLACKBOX_ADDR        (FLASH_BASE + FLASH_SIZE - FLASH_SECTOR_SIZE + 0x1C00)
// 0x080E0000 + 0x1C00 = 实际存储位置 (避开Bootloader)

/* 黑匣子大小 */
#define BLACKBOX_SIZE        256
#define BLACKBOX_MAGIC       0xB0B5      // "B0B5" 标识

/* 记录条目数 */
#define BB_HISTORY_SIZE      5           // 最后5个快照

/* ============================================================================
 * 数据结构
 * ============================================================================ */

/* 单个快照 */
typedef struct {
    uint32_t timestamp;        // 时间戳 (ms)
    float lambda;              // λ值
    float pitch;               // 俯仰角
    float roll;                // 横滚角
    uint8_t state;             // 状态机状态
    uint8_t node_active[8];    // 节点状态
} __attribute__((packed)) bb_snapshot_t;

/* 黑匣子头 */
typedef struct {
    uint16_t magic;            // 标识: 0xB0B5
    uint16_t version;           // 版本
    uint32_t total_records;     // 总记录数
    uint32_t last_timestamp;    // 最后时间戳
    uint8_t  last_state;       // 最后状态
    uint8_t  reserved[5];      // 保留
} __attribute__((packed)) bb_header_t;

/* 完整黑匣子 */
typedef struct {
    bb_header_t header;
    bb_snapshot_t snapshots[BB_HISTORY_SIZE];
    uint32_t checksum;         // CRC32校验
} __attribute__((packed)) blackbox_t;

/* ============================================================================
 * 状态
 * ============================================================================ */

static blackbox_t g_blackbox;
static uint8_t g_initialized = 0;
static uint32_t g_record_count = 0;

/* ============================================================================
 * Flash操作 (需适配具体芯片)
 * ============================================================================ */

static FLASH_EraseInitTypeDef erase_init;
static uint32_t sector_error;

/**
 * v5_flash_unlock - 解锁Flash
 */
static void v5_flash_unlock(void)
{
    HAL_FLASH_Unlock();
}

/**
 * v5_flash_lock - 锁定Flash
 */
static void v5_flash_lock(void)
{
    HAL_FLASH_Lock();
}

/**
 * v5_flash_erase_sector - 擦除扇区
 */
static int v5_flash_erase_sector(uint32_t addr)
{
    erase_init.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase_init.Sector = FLASH_LAST_SECTOR;
    erase_init.NbSectors = 1;
    erase_init.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    
    return HAL_FLASHEx_Erase(&erase_init, &sector_error);
}

/**
 * v5_flash_write - 写数据
 */
static int v5_flash_write(uint32_t addr, void *data, uint32_t size)
{
    uint32_t *src = (uint32_t*)data;
    uint32_t *dst = (uint32_t*)addr;
    uint32_t words = (size + 3) / 4;
    
    for (uint32_t i = 0; i < words; i++) {
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, 
                               (uint32_t)(dst + i), 
                               src[i]) != HAL_OK) {
            return -1;
        }
    }
    
    return 0;
}

/**
 * v5_flash_read - 读数据
 */
static void v5_flash_read(uint32_t addr, void *data, uint32_t size)
{
    memcpy(data, (void*)addr, size);
}

/* ============================================================================
 * CRC32校验
 * ============================================================================ */

static uint32_t v5_crc32(void *data, uint32_t size)
{
    // 简化版CRC32
    uint32_t crc = 0xFFFFFFFF;
    uint8_t *bytes = (uint8_t*)data;
    
    for (uint32_t i = 0; i < size; i++) {
        crc ^= bytes[i];
        for (int j = 0; j < 8; j++) {
            crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
        }
    }
    
    return crc ^ 0xFFFFFFFF;
}

/* ============================================================================
 * 黑匣子API
 * ============================================================================ */

/**
 * v5_blackbox_init - 初始化黑匣子
 */
void v5_blackbox_init(void)
{
    if (g_initialized) return;
    
    /* 从Flash读取现有数据 */
    v5_flash_read(BLACKBOX_ADDR, &g_blackbox, sizeof(blackbox_t));
    
    /* 检查标识 */
    if (g_blackbox.header.magic != BLACKBOX_MAGIC) {
        /* 首次初始化 */
        memset(&g_blackbox, 0, sizeof(blackbox_t));
        g_blackbox.header.magic = BLACKBOX_MAGIC;
        g_blackbox.header.version = 1;
        g_record_count = 0;
    } else {
        g_record_count = g_blackbox.header.total_records;
    }
    
    g_initialized = 1;
}

/**
 * v5_blackbox_save_snapshot - 保存当前快照
 */
int v5_blackbox_save_snapshot(float lambda, float pitch, float roll,
                              uint8_t state, uint8_t *node_active)
{
    if (!g_initialized) return -1;
    
    /* 获取时间戳 */
    uint32_t now = HAL_GetTick();
    
    /* 创建快照 */
    bb_snapshot_t snap;
    snap.timestamp = now;
    snap.lambda = lambda;
    snap.pitch = pitch;
    snap.roll = roll;
    snap.state = state;
    memcpy(snap.node_active, node_active, 8);
    
    /* 保存到历史 (环形缓冲) */
    uint32_t idx = g_record_count % BB_HISTORY_SIZE;
    g_blackbox.snapshots[idx] = snap;
    
    /* 更新头 */
    g_blackbox.header.total_records++;
    g_blackbox.header.last_timestamp = now;
    g_blackbox.header.last_state = state;
    
    /* 计算校验 */
    g_blackbox.checksum = v5_crc32(&g_blackbox, 
                                   sizeof(blackbox_t) - 4);
    
    /* 写入Flash */
    v5_flash_unlock();
    v5_flash_erase_sector(BLACKBOX_ADDR);
    v5_flash_write(BLACKBOX_ADDR, &g_blackbox, sizeof(blackbox_t));
    v5_flash_lock();
    
    g_record_count++;
    
    return 0;
}

/**
 * v5_blackbox_save_crash - 保存崩溃状态 (紧急)
 *
 * @note: 立即调用，不等待
 */
void v5_blackbox_save_crash(float lambda, float pitch, float roll,
                           uint8_t state, uint8_t *node_active, 
                           uint32_t error_code)
{
    if (!g_initialized) return;
    
    /* 创建崩溃快照 */
    bb_snapshot_t snap;
    snap.timestamp = HAL_GetTick();
    snap.lambda = lambda;
    snap.pitch = pitch;
    snap.roll = roll;
    snap.state = state | 0x80;  // 最高位表示崩溃
    memcpy(snap.node_active, node_active, 8);
    
    /* 保存到Flash (跳过校验，先保存数据) */
    v5_flash_unlock();
    v5_flash_erase_sector(BLACKBOX_ADDR);
    v5_flash_write(BLACKBOX_ADDR, &snap, sizeof(bb_snapshot_t));
    v5_flash_lock();
}

/**
 * v5_blackbox_get_last_snapshot - 获取最后快照
 */
bb_snapshot_t v5_blackbox_get_last_snapshot(void)
{
    uint32_t idx = (g_record_count + BB_HISTORY_SIZE - 1) % BB_HISTORY_SIZE;
    return g_blackbox.snapshots[idx];
}

/**
 * v5_blackbox_print_last5 - 打印最后5个快照
 */
void v5_blackbox_print_last5(void)
{
    printf("\n[Blackbox Last 5 Snapshots]\n");
    printf("Total records: %lu\n", g_blackbox.header.total_records);
    
    for (int i = 0; i < BB_HISTORY_SIZE; i++) {
        uint32_t idx = (g_record_count + BB_HISTORY_SIZE - 1 - i) % BB_HISTORY_SIZE;
        bb_snapshot_t *snap = &g_blackbox.snapshots[idx];
        
        if (snap->timestamp == 0) continue;
        
        printf("  #%lu: t=%lu ms, λ=%.4f, pitch=%.2f°, roll=%.2f°, state=%d\n",
               g_record_count - i,
               snap->timestamp,
               snap->lambda,
               snap->pitch * 180/3.14,
               snap->roll * 180/3.14,
               snap->state);
    }
}

/**
 * v5_blackbox_dump - 导出完整黑匣子
 */
void v5_blackbox_dump(void)
{
    printf("\n[Blackbox Dump]\n");
    printf("Magic: 0x%04X\n", g_blackbox.header.magic);
    printf("Version: %d\n", g_blackbox.header.version);
    printf("Total records: %lu\n", g_blackbox.header.total_records);
    printf("Last timestamp: %lu\n", g_blackbox.header.last_timestamp);
    printf("Last state: %d\n", g_blackbox.header.last_state);
    printf("Checksum: 0x%08lX\n", g_blackbox.checksum);
    
    v5_blackbox_print_last5();
}

/**
 * v5_blackbox_clear - 清空黑匣子
 */
void v5_blackbox_clear(void)
{
    v5_flash_unlock();
    v5_flash_erase_sector(BLACKBOX_ADDR);
    v5_flash_lock();
    
    memset(&g_blackbox, 0, sizeof(blackbox_t));
    g_blackbox.header.magic = BLACKBOX_MAGIC;
    g_record_count = 0;
}

/**
 * v5_blackbox_get_stats - 获取统计
 */
void v5_blackbox_get_stats(uint32_t *total, uint32_t *last_time, uint8_t *last_state)
{
    *total = g_blackbox.header.total_records;
    *last_time = g_blackbox.header.last_timestamp;
    *last_state = g_blackbox.header.last_state;
}
