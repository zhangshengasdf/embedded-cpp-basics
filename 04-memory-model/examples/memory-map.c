/**
 * memory-map.c - 内存映射示例
 *
 * 演示变量在不同内存段(.data, .bss, .rodata)中的分布。
 * 适用于主机环境和STM32目标(需适配printf输出)。
 *
 * 编译(主机): gcc -std=c99 -Wall -Wextra -o memory-map memory-map.c
 * 编译(STM32): arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -c memory-map.c
 *
 * 查看段信息: arm-none-eabi-objdump -h memory-map.o
 * 查看符号: arm-none-eabi-nm memory-map.o
 */

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

/* ============================================================
 * 1. .data段 —— 有初始值的全局变量 (存放在SRAM, 初始值在Flash中)
 * ============================================================ */
uint32_t global_init_42   = 42;
uint32_t global_init_100  = 100;
int32_t  global_signed    = -1;
uint8_t  global_byte      = 0xAB;

/* ============================================================
 * 2. .bss段 —— 无初始值的全局变量 (存放在SRAM, 启动时清零)
 * ============================================================ */
uint32_t global_bss_u32;
int32_t  global_bss_i32;
uint8_t  global_bss_array[64];

/* ============================================================
 * 3. .rodata段 —— const常量 (存放在Flash)
 * ============================================================ */
const uint32_t const_value     = 99;
const char     const_string[]  = "Hello STM32";
const uint8_t  const_table[4]  = {0x10, 0x20, 0x30, 0x40};

/* ============================================================
 * 4. static变量 —— 静态存储期
 * ============================================================ */
static uint32_t static_init   = 7;     // .data段
static uint32_t static_bss;            // .bss段
static const uint32_t static_const = 8; // .rodata段

/* ============================================================
 * 5. 位带别名宏 (仅STM32有效, 主机上用于演示概念)
 * ============================================================ */

/* SRAM位带区域: 0x22000000 - 0x23FFFFFF
 * 计算公式: alias_addr = 0x22000000 + (byte_offset * 32) + (bit_number * 4)
 */
#define BITBAND_SRAM(addr, bit) \
    ((volatile uint32_t*)(0x22000000UL + \
     ((uint32_t)(addr) - 0x20000000UL) * 32 + (uint32_t)(bit) * 4))

/**
 * print_section_info - 打印变量的内存段信息
 *
 * 在主机上使用printf, 在STM32上可替换为UART输出。
 */
static void print_section_info(void)
{
    printf("=== 内存段分布 ===\n\n");

    /* .rodata段 (Flash) */
    printf("[.rodata 段 - Flash]\n");
    printf("  const_value     = %u, 地址: %p\n",
           (unsigned)const_value, (void*)&const_value);
    printf("  const_string    = \"%s\", 地址: %p\n",
           const_string, (void*)const_string);
    printf("  const_table     地址: %p\n", (void*)const_table);
    printf("  static_const    = %u, 地址: %p\n",
           (unsigned)static_const, (void*)&static_const);

    /* .data段 (SRAM) */
    printf("\n[.data 段 - SRAM, 有初始值]\n");
    printf("  global_init_42  = %u, 地址: %p\n",
           (unsigned)global_init_42, (void*)&global_init_42);
    printf("  global_init_100 = %u, 地址: %p\n",
           (unsigned)global_init_100, (void*)&global_init_100);
    printf("  global_signed   = %d, 地址: %p\n",
           (int)global_signed, (void*)&global_signed);
    printf("  global_byte     = 0x%02X, 地址: %p\n",
           global_byte, (void*)&global_byte);
    printf("  static_init     = %u, 地址: %p\n",
           (unsigned)static_init, (void*)&static_init);

    /* .bss段 (SRAM) */
    printf("\n[.bss 段 - SRAM, 初始为零]\n");
    printf("  global_bss_u32  = %u, 地址: %p\n",
           (unsigned)global_bss_u32, (void*)&global_bss_u32);
    printf("  global_bss_i32  = %d, 地址: %p\n",
           (int)global_bss_i32, (void*)&global_bss_i32);
    printf("  global_bss_array地址: %p (大小: %u字节)\n",
           (void*)global_bss_array, (unsigned)sizeof(global_bss_array));
    printf("  static_bss      = %u, 地址: %p\n",
           (unsigned)static_bss, (void*)&static_bss);

    /* 栈 */
    printf("\n[栈 - SRAM, 局部变量]\n");
    uint32_t stack_local = 0xDEADBEEF;
    printf("  stack_local     = 0x%08X, 地址: %p\n",
           (unsigned)stack_local, (void*)&stack_local);

    /* 堆 */
    printf("\n[堆 - SRAM, 动态分配]\n");
    uint8_t *heap_ptr = (uint8_t*)malloc(16);
    if (heap_ptr != NULL) {
        printf("  heap_ptr(16B)   地址: %p\n", (void*)heap_ptr);
        free(heap_ptr);
    }
}

/**
 * show_address_order - 展示各段的地址排列顺序
 *
 * STM32典型地址范围:
 *   Flash (.rodata): 0x08000000 起
 *   SRAM  (.data/.bss): 0x20000000 起
 *   栈: SRAM末尾向低地址生长
 *   堆: .bss之后向高地址生长
 */
static void show_address_order(void)
{
    printf("\n=== 地址排列顺序 (低→高) ===\n\n");

    const uint32_t *addrs[] = {
        (const uint32_t*)&const_value,       /* .rodata (Flash) */
        (const uint32_t*)&global_init_42,    /* .data   (SRAM) */
        (const uint32_t*)&global_bss_u32,    /* .bss    (SRAM) */
        (const uint32_t*)&static_init,       /* .data   (SRAM) */
        (const uint32_t*)&static_bss,        /* .bss    (SRAM) */
    };
    const char *labels[] = {
        "const_value  (.rodata)",
        "global_init  (.data)",
        "global_bss   (.bss)",
        "static_init  (.data)",
        "static_bss   (.bss)",
    };

    /* 简单冒泡排序按地址排列 */
    for (int i = 0; i < 4; i++) {
        for (int j = i + 1; j < 5; j++) {
            if (addrs[i] > addrs[j]) {
                const uint32_t *tmp_a = addrs[i];
                const char *tmp_l = labels[i];
                addrs[i] = addrs[j];
                labels[i] = labels[j];
                addrs[j] = tmp_a;
                labels[j] = tmp_l;
            }
        }
    }

    for (int i = 0; i < 5; i++) {
        printf("  %p  %s\n", (void*)addrs[i], labels[i]);
    }
}

/**
 * demonstrate_bitband - 演示位带操作的概念
 *
 * 注意: 在主机上, 位带地址(0x22000000+)是无效的,
 * 此处仅演示地址计算逻辑。
 */
static void demonstrate_bitband(void)
{
    printf("\n=== 位带地址计算演示 ===\n\n");

    uint32_t flags = 0;

    /* 演示地址计算 (不实际解引用, 因为主机上无效) */
    printf("  flags 变量地址: %p\n", (void*)&flags);
    printf("  flags 当前值: 0x%08X\n", (unsigned)flags);

    /* 计算bit3的位带别名地址 */
    volatile uint32_t *bb_addr = BITBAND_SRAM(&flags, 3);
    printf("  flags.bit3 位带别名地址: %p\n", (void*)bb_addr);

    /* 在STM32上可以直接: *bb_addr = 1; 原子设置bit3 */
    /* 在主机上演示普通位操作: */
    flags |= (1U << 3);
    printf("  flags 设置bit3后: 0x%08X\n", (unsigned)flags);
}

int main(void)
{
    printf("========================================\n");
    printf("  内存映射示例 - memory-map.c\n");
    printf("========================================\n");

    print_section_info();
    show_address_order();
    demonstrate_bitband();

    printf("\n========================================\n");
    printf("  提示: 使用以下命令查看段信息:\n");
    printf("  arm-none-eabi-objdump -h memory-map.o\n");
    printf("  arm-none-eabi-nm memory-map.o\n");
    printf("========================================\n");

    return 0;
}
