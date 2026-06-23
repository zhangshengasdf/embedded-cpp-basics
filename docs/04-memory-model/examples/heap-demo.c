/**
 * heap-demo.c - 堆演示
 *
 * 演示malloc/free的使用、堆碎片化问题以及静态分配替代方案。
 * 适用于主机环境和STM32目标(需实现malloc/free)。
 *
 * 编译(主机): gcc -std=c99 -Wall -Wextra -o heap-demo heap-demo.c
 * 编译(STM32): arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -c heap-demo.c
 */

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

/* ============================================================
 * 1. 基本的malloc/free使用
 * ============================================================ */

/**
 * basic_malloc_demo - 演示malloc和free的基本用法
 *
 * 在嵌入式中, malloc可能失败, 必须检查返回值。
 */
static void basic_malloc_demo(void)
{
    printf("=== 基本malloc/free ===\n\n");

    /* 分配单个变量 */
    uint32_t *val = (uint32_t*)malloc(sizeof(uint32_t));
    if (val == NULL) {
        printf("  错误: malloc失败!\n");
        return;
    }
    *val = 42;
    printf("  分配uint32_t: 值=%u, 地址=%p\n", (unsigned)*val, (void*)val);

    free(val);
    val = NULL;  /* 防止悬空指针 */
    printf("  已释放, 指针置NULL\n");

    /* 分配数组 */
    size_t count = 10;
    uint8_t *arr = (uint8_t*)malloc(count * sizeof(uint8_t));
    if (arr == NULL) {
        printf("  错误: malloc失败!\n");
        return;
    }

    /* 初始化并使用 */
    for (size_t i = 0; i < count; i++) {
        arr[i] = (uint8_t)(i * 10);
    }

    printf("  分配数组[%zu]: ", count);
    for (size_t i = 0; i < count; i++) {
        printf("%u ", arr[i]);
    }
    printf("\n  地址: %p (大小: %zu字节)\n",
           (void*)arr, count * sizeof(uint8_t));

    free(arr);
    arr = NULL;
    printf("  已释放\n\n");
}

/* ============================================================
 * 2. 堆碎片化演示
 * ============================================================ */

/**
 * demonstrate_fragmentation - 演示堆碎片化问题
 *
 * 碎片化过程:
 * 1. 分配多个小块
 * 2. 释放交替的块, 产生空洞
 * 3. 尝试分配大块, 可能失败
 */
static void demonstrate_fragmentation(void)
{
    printf("=== 堆碎片化演示 ===\n\n");

    #define NUM_BLOCKS  8
    #define BLOCK_SIZE  64

    void *blocks[NUM_BLOCKS] = {NULL};

    /* 步骤1: 分配8个块 */
    printf("  步骤1: 分配%d个块 (每块%d字节)\n", NUM_BLOCKS, BLOCK_SIZE);
    for (int i = 0; i < NUM_BLOCKS; i++) {
        blocks[i] = malloc(BLOCK_SIZE);
        if (blocks[i] == NULL) {
            printf("    块%d分配失败!\n", i);
            /* 释放已分配的块 */
            for (int j = 0; j < i; j++) {
                free(blocks[j]);
            }
            return;
        }
        memset(blocks[i], (uint8_t)(i + 1), BLOCK_SIZE);
        printf("    块%d: %p\n", i, blocks[i]);
    }

    /* 步骤2: 释放偶数索引的块 (产生碎片) */
    printf("\n  步骤2: 释放偶数索引的块 (0,2,4,6)\n");
    for (int i = 0; i < NUM_BLOCKS; i += 2) {
        free(blocks[i]);
        blocks[i] = NULL;
        printf("    释放块%d\n", i);
    }

    /* 步骤3: 尝试分配大块 */
    printf("\n  步骤3: 尝试分配 %d 字节的连续块\n", BLOCK_SIZE * 3);
    void *big_block = malloc(BLOCK_SIZE * 3);

    if (big_block != NULL) {
        printf("    成功! 地址: %p\n", big_block);
        printf("    (总空闲空间足够, 且幸运地找到连续区域)\n");
        free(big_block);
    } else {
        printf("    失败! 虽然总空闲: %d字节, 但碎片化导致无法分配\n",
               BLOCK_SIZE * 4);
        printf("    这就是碎片化的问题!\n");
    }

    /* 清理: 释放剩余的块 */
    printf("\n  清理: 释放剩余块\n");
    for (int i = 1; i < NUM_BLOCKS; i += 2) {
        free(blocks[i]);
        blocks[i] = NULL;
    }

    #undef NUM_BLOCKS
    #undef BLOCK_SIZE
    printf("\n");
}

/* ============================================================
 * 3. 静态分配替代方案
 * ============================================================ */

#define SENSOR_MAX_COUNT    8
#define SENSOR_NAME_LEN     16
#define DATA_BUFFER_SIZE    128

/**
 * SensorData - 使用静态分配的传感器数据结构
 *
 * 所有缓冲区在编译时确定大小, 无需动态分配。
 */
typedef struct {
    char     name[SENSOR_NAME_LEN];
    uint16_t values[SENSOR_MAX_COUNT];
    uint8_t  count;
    uint8_t  buffer[DATA_BUFFER_SIZE];
} SensorData;

/* 静态分配的全局实例 */
static SensorData g_sensors[4];  /* 最多4个传感器 */

/**
 * static_allocation_demo - 演示静态分配的优势
 *
 * 优点:
 * - 无malloc失败风险
 * - 无内存碎片
 * - 分配速度极快(编译时完成)
 * - 内存布局可预测
 */
static void static_allocation_demo(void)
{
    printf("=== 静态分配替代方案 ===\n\n");

    /* 初始化传感器 */
    for (int i = 0; i < 4; i++) {
        snprintf(g_sensors[i].name, SENSOR_NAME_LEN, "Sensor_%d", i);
        g_sensors[i].count = 0;
    }

    /* 添加数据 */
    for (int s = 0; s < 4; s++) {
        for (int v = 0; v < SENSOR_MAX_COUNT; v++) {
            g_sensors[s].values[v] = (uint16_t)(s * 100 + v);
            g_sensors[s].count++;
        }
    }

    /* 打印信息 */
    printf("  静态分配的传感器数组: %p\n", (void*)g_sensors);
    printf("  单个SensorData大小: %zu字节\n", sizeof(SensorData));
    printf("  总大小: %zu字节\n", sizeof(g_sensors));

    for (int i = 0; i < 4; i++) {
        printf("  %s: %u个值, 首值=%u\n",
               g_sensors[i].name, g_sensors[i].count, g_sensors[i].values[0]);
    }

    printf("\n  优势: 无malloc失败, 无碎片, 布局可预测\n\n");
}

/* ============================================================
 * 4. 内存池 (Memory Pool) 替代方案
 * ============================================================ */

#define POOL_BLOCK_SIZE   64
#define POOL_BLOCK_COUNT  16

/**
 * MemPool - 简单的固定大小内存池
 *
 * 内存池是嵌入式中替代malloc的常用方案:
 * - 预分配固定数量的块
 * - 分配/释放速度O(1)
 * - 无碎片化
 */
typedef struct {
    uint8_t  memory[POOL_BLOCK_COUNT][POOL_BLOCK_SIZE];
    uint8_t  used[POOL_BLOCK_COUNT];  /* 0=空闲, 1=已分配 */
    uint32_t alloc_count;
    uint32_t free_count;
} MemPool;

static MemPool g_pool;

static void pool_init(MemPool *pool)
{
    memset(pool->used, 0, sizeof(pool->used));
    pool->alloc_count = 0;
    pool->free_count = 0;
}

static void *pool_alloc(MemPool *pool)
{
    for (int i = 0; i < POOL_BLOCK_COUNT; i++) {
        if (!pool->used[i]) {
            pool->used[i] = 1;
            pool->alloc_count++;
            return pool->memory[i];
        }
    }
    return NULL;  /* 池已满 */
}

static void pool_free(MemPool *pool, void *ptr)
{
    if (ptr == NULL) return;

    /* 计算块索引 */
    ptrdiff_t offset = (uint8_t*)ptr - pool->memory[0];
    if (offset >= 0 && offset < (ptrdiff_t)sizeof(pool->memory)) {
        int index = (int)(offset / POOL_BLOCK_SIZE);
        pool->used[index] = 0;
        pool->free_count++;
    }
}

static void pool_demo(void)
{
    printf("=== 内存池演示 ===\n\n");

    pool_init(&g_pool);

    printf("  池大小: %d块 x %d字节 = %zu字节\n",
           POOL_BLOCK_COUNT, POOL_BLOCK_SIZE, sizeof(g_pool.memory));

    /* 从池中分配 */
    void *blocks[4];
    for (int i = 0; i < 4; i++) {
        blocks[i] = pool_alloc(&g_pool);
        if (blocks[i] != NULL) {
            memset(blocks[i], (uint8_t)(i + 0x10), POOL_BLOCK_SIZE);
            printf("  分配块%d: %p\n", i, blocks[i]);
        }
    }

    printf("  分配次数: %u\n", (unsigned)g_pool.alloc_count);

    /* 释放 */
    for (int i = 0; i < 4; i++) {
        pool_free(&g_pool, blocks[i]);
    }
    printf("  释放次数: %u\n", (unsigned)g_pool.free_count);
    printf("  无碎片化! 分配/释放都是O(1)\n\n");
}

/* ============================================================
 * main
 * ============================================================ */

int main(void)
{
    printf("========================================\n");
    printf("  堆演示 - heap-demo.c\n");
    printf("========================================\n\n");

    basic_malloc_demo();
    demonstrate_fragmentation();
    static_allocation_demo();
    pool_demo();

    printf("========================================\n");
    printf("  嵌入式最佳实践:\n");
    printf("  1. 优先静态分配\n");
    printf("  2. 避免运行时malloc\n");
    printf("  3. 使用内存池替代动态分配\n");
    printf("  4. 如必须用堆, 预分配+固定大小\n");
    printf("========================================\n");

    return 0;
}
