/**
 * volatile-optim.c — volatile 与编译器优化的对比实验
 *
 * 本文件展示 volatile 如何影响编译器优化行为。
 * 编译命令:
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -S volatile-optim.c -o volatile_O0.s
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S volatile-optim.c -o volatile_O2.s
 *
 * 对比两份汇编，观察循环中 ldr 指令的次数。
 */

#include <stdint.h>

/* ============================================================
 * 示例 1: 等待硬件标志 — 无 volatile（错误写法）
 * ============================================================
 * 编译器认为 *flag 在循环中不会改变，
 * 所以将 ldr 移到循环外，导致死循环。
 */
void wait_flag_wrong(void) {
    uint32_t *flag = (uint32_t *)0x40000000;
    while (*flag == 0) {
        /* 等待硬件置位 */
    }
}

/* ============================================================
 * 示例 2: 等待硬件标志 — 有 volatile（正确写法）
 * ============================================================
 * volatile 告诉编译器：*flag 可能被外部因素改变，
 * 必须每次都从内存重新读取。
 */
void wait_flag_correct(void) {
    volatile uint32_t *flag = (volatile uint32_t *)0x40000000;
    while (*flag == 0) {
        /* 等待硬件置位 — 每次循环都读内存 */
    }
}

/* ============================================================
 * 示例 3: 多次读取同一寄存器 — 无 volatile
 * ============================================================
 * 编译器认为两次读取结果相同，只生成一次 ldr。
 */
uint32_t read_reg_wrong(void) {
    uint32_t *reg = (uint32_t *)0x40000024;  /* 假设是 TIM2->CNT */
    uint32_t first  = *reg;
    uint32_t second = *reg;
    return first + second;
}

/* ============================================================
 * 示例 4: 多次读取同一寄存器 — 有 volatile
 * ============================================================
 * 每次 *reg 都会生成独立的 ldr 指令。
 */
uint32_t read_reg_correct(void) {
    volatile uint32_t *reg = (volatile uint32_t *)0x40000024;
    uint32_t first  = *reg;
    uint32_t second = *reg;
    return first + second;
}

/* ============================================================
 * 示例 5: 中断标志轮询 — 无 volatile
 * ============================================================
 * ISR 中修改 flag，但编译器在 main 循环中看不到这个修改，
 * 可能将 flag 缓存到寄存器，导致永远读到初始值。
 */
static uint8_t flag_no_vol = 0;

/* 模拟 ISR（编译器看不到这个函数会被中断调用） */
void simulate_isr(void) {
    flag_no_vol = 1;
}

uint8_t poll_flag_wrong(void) {
    while (flag_no_vol == 0) {
        /* 可能永远等不到 */
    }
    return flag_no_vol;
}

/* ============================================================
 * 示例 6: 中断标志轮询 — 有 volatile
 * ============================================================
 * volatile 保证每次都从内存读取 flag 的值。
 */
static volatile uint8_t flag_with_vol = 0;

void simulate_isr_volatile(void) {
    flag_with_vol = 1;
}

uint8_t poll_flag_correct(void) {
    while (flag_with_vol == 0) {
        /* 正确等待 ISR 设置标志 */
    }
    return flag_with_vol;
}

/* ============================================================
 * 示例 7: 延时循环 — 无 volatile（会被优化掉）
 * ============================================================
 * -O2 下空循环会被完全删除。
 */
void delay_wrong(void) {
    for (uint32_t i = 0; i < 100000; i++) {
        /* 空循环 — 编译器直接删除整个循环 */
    }
}

/* ============================================================
 * 示例 8: 延时循环 — 有 volatile（保留循环）
 * ============================================================
 * volatile 计数器阻止编译器删除循环。
 */
void delay_correct(void) {
    volatile uint32_t i;
    for (i = 0; i < 100000; i++) {
        /* volatile 保证每次 i++ 都写入内存 */
    }
}
