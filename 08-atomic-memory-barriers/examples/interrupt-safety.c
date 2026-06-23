/**
 * @file  interrupt-safety.c
 * @brief 中断安全与临界区保护演示
 *
 * 演示内容:
 *   1. __disable_irq / __enable_irq 的使用
 *   2. 临界区保护宏的实现
 *   3. 用关中断实现原子 add
 *   4. 保存/恢复中断状态（支持嵌套）
 *   5. 替代方案: LDREX/STREX
 *
 * 编译(主机): gcc -std=c11 -Wall -Wextra -o interrupt-safety interrupt-safety.c
 * 编译(STM32): arm-none-eabi-gcc -std=c11 -Wall -Wextra -mcpu=cortex-m3 -mthumb -O2 -c interrupt-safety.c
 */

#include <stdint.h>
#include <stdio.h>


/* ============================================================
 * 1. 平台抽象层
 * ============================================================ */

/*
 * 在真实 STM32 上，__disable_irq / __enable_irq 由 CMSIS 提供。
 * 在主机上演示时，我们模拟这些操作。
 */

#if defined(__ARM_ARCH) || defined(__arm__)

/* ARM 目标: 使用内联汇编实现（不依赖 CMSIS 头文件）
 *
 * 在实际 STM32 项目中，建议使用 CMSIS 提供的函数:
 *   #include "core_cm3.h"
 *   __disable_irq() / __enable_irq()
 *   __get_PRIMASK() / __set_PRIMASK()
 *
 * 这里使用内联汇编是为了让示例代码在没有 CMSIS 的环境中也能编译。
 */

static inline void __disable_irq(void) {
    __asm__ __volatile__("cpsid i" ::: "memory");
}

static inline void __enable_irq(void) {
    __asm__ __volatile__("cpsie i" ::: "memory");
}

static inline uint32_t __get_PRIMASK(void) {
    uint32_t primask;
    __asm__ __volatile__("mrs %0, primask" : "=r"(primask));
    return primask;
}

static inline void __set_PRIMASK(uint32_t primask) {
    __asm__ __volatile__("msr primask, %0" :: "r"(primask) : "memory");
}

#else

/* 主机环境: 模拟实现 */
static volatile int _irq_enabled = 1;

static inline void __disable_irq(void) {
    _irq_enabled = 0;
}

static inline void __enable_irq(void) {
    _irq_enabled = 1;
}

static inline uint32_t __get_PRIMASK(void) {
    return _irq_enabled ? 0 : 1;
}

static inline void __set_PRIMASK(uint32_t primask) {
    _irq_enabled = (primask == 0) ? 1 : 0;
}

#endif


/* ============================================================
 * 2. 临界区保护宏
 * ============================================================ */

/**
 * 简单临界区 (不支持嵌套)
 *
 * 直接关中断/开中断。如果在已关中断的代码中再次调用，
 * 退出内层临界区时会错误地开中断。
 */
#define CRITICAL_ENTER()  __disable_irq()
#define CRITICAL_EXIT()   __enable_irq()

/**
 * 安全临界区 (支持嵌套)
 *
 * 保存当前中断状态，退出时恢复。
 * 可以安全地嵌套调用。
 */
#define CRITICAL_ENTER_SAVED() \
    do { \
        uint32_t _saved_primask = __get_PRIMASK(); \
        __disable_irq();

#define CRITICAL_EXIT_SAVED() \
        __set_PRIMASK(_saved_primask); \
    } while (0)


/* ============================================================
 * 3. 原子操作实现
 * ============================================================ */

static volatile uint32_t shared_counter = 0;

/**
 * atomic_add_irq - 用关中断实现的原子加法
 *
 * @param addr  要操作的变量地址
 * @param val   要加的值
 * @return      加之前的旧值
 *
 * 这是最简单、最可靠的原子操作实现，适用于单核 MCU。
 * 缺点: 关中断期间无法响应中断，增加中断延迟。
 */
static uint32_t atomic_add_irq(volatile uint32_t *addr, uint32_t val)
{
    uint32_t old;

    __disable_irq();
    old = *addr;
    *addr = old + val;
    __enable_irq();

    return old;
}

/**
 * atomic_sub_irq - 用关中断实现的原子减法
 */
static uint32_t atomic_sub_irq(volatile uint32_t *addr, uint32_t val)
{
    uint32_t old;

    __disable_irq();
    old = *addr;
    *addr = old - val;
    __enable_irq();

    return old;
}

/**
 * atomic_set_bits_irq - 用关中断实现的原子置位
 *
 * 原子地将某些位置 1（读-改-写保护）
 */
static void atomic_set_bits_irq(volatile uint32_t *addr, uint32_t bits)
{
    __disable_irq();
    *addr |= bits;
    __enable_irq();
}

/**
 * atomic_clear_bits_irq - 用关中断实现的原子清位
 */
static void atomic_clear_bits_irq(volatile uint32_t *addr, uint32_t bits)
{
    __disable_irq();
    *addr &= ~bits;
    __enable_irq();
}


/* ============================================================
 * 4. 演示函数
 * ============================================================ */

/**
 * demonstrate_disable_enable - 演示 __disable_irq / __enable_irq
 *
 * 展示关中断的基本用法和效果。
 */
static void demonstrate_disable_enable(void)
{
    printf("=== __disable_irq / __enable_irq 演示 ===\n\n");

    printf("初始状态: 中断%s\n", __get_PRIMASK() ? "禁用" : "使能");

    __disable_irq();
    printf("关中断后: 中断%s\n", __get_PRIMASK() ? "禁用" : "使能");
    printf("  → 此时所有可配置中断被屏蔽\n");

    __enable_irq();
    printf("开中断后: 中断%s\n\n", __get_PRIMASK() ? "禁用" : "使能");
}


/**
 * demonstrate_critical_section - 演示临界区保护
 *
 * 展示简单临界区和安全临界区的区别。
 */
static void demonstrate_critical_section(void)
{
    printf("=== 临界区保护演示 ===\n\n");

    shared_counter = 0;

    /* 简单临界区 */
    printf("[简单临界区] CRITICAL_ENTER / CRITICAL_EXIT:\n");
    CRITICAL_ENTER();
    shared_counter++;
    shared_counter++;
    shared_counter++;
    CRITICAL_EXIT();
    printf("  counter = %u (期望: 3)\n\n", (unsigned)shared_counter);

    /* 安全临界区 (支持嵌套) */
    shared_counter = 0;
    printf("[安全临界区] CRITICAL_ENTER_SAVED / CRITICAL_EXIT_SAVED:\n");
    CRITICAL_ENTER_SAVED();
    shared_counter++;  /* 外层临界区 */
    printf("  外层: counter = %u\n", (unsigned)shared_counter);

    /* 嵌套的临界区 */
    CRITICAL_ENTER_SAVED();
    shared_counter++;  /* 内层临界区 */
    printf("  内层: counter = %u\n", (unsigned)shared_counter);
    CRITICAL_EXIT_SAVED();  /* 恢复外层状态，不真正开中断 */

    shared_counter++;  /* 仍然在临界区中 */
    printf("  外层继续: counter = %u\n", (unsigned)shared_counter);
    CRITICAL_EXIT_SAVED();  /* 真正恢复中断 */

    printf("  最终: counter = %u (期望: 3)\n\n", (unsigned)shared_counter);
}


/**
 * demonstrate_atomic_add - 演示用关中断实现的原子加法
 *
 * 展示在中断环境下安全递增共享变量。
 */
static void demonstrate_atomic_add(void)
{
    printf("=== 原子加法演示 ===\n\n");

    shared_counter = 0;

    printf("使用 atomic_add_irq 安全递增:\n");
    for (int i = 0; i < 5; i++) {
        uint32_t prev = atomic_add_irq(&shared_counter, 10);
        printf("  第 %d 次: 之前=%u, 之后=%u\n",
               i + 1, (unsigned)prev, (unsigned)(prev + 10));
    }
    printf("  最终: counter = %u (期望: 50)\n\n", (unsigned)shared_counter);

    printf("使用 atomic_sub_irq 安全递减:\n");
    for (int i = 0; i < 3; i++) {
        uint32_t prev = atomic_sub_irq(&shared_counter, 5);
        printf("  第 %d 次: 之前=%u, 之后=%u\n",
               i + 1, (unsigned)prev, (unsigned)(prev - 5));
    }
    printf("  最终: counter = %u (期望: 35)\n\n", (unsigned)shared_counter);
}


/**
 * demonstrate_bit_operations - 演示原子位操作
 *
 * 在中断环境下，GPIO 寄存器的读-改-写操作也需要保护。
 * (在 STM32 上，GPIOC->ODR |= (1<<13) 不是原子的)
 */
static void demonstrate_bit_operations(void)
{
    printf("=== 原子位操作演示 ===\n\n");

    volatile uint32_t simulated_odr = 0;

    printf("模拟 GPIO ODR 寄存器:\n");
    printf("  初始值: 0x%08X\n", (unsigned)simulated_odr);

    /* 安全地设置位 */
    atomic_set_bits_irq(&simulated_odr, (1U << 13) | (1U << 5));
    printf("  设置 bit13,bit5: 0x%08X (期望: 0x2020)\n",
           (unsigned)simulated_odr);

    /* 安全地清除位 */
    atomic_clear_bits_irq(&simulated_odr, (1U << 5));
    printf("  清除 bit5: 0x%08X (期望: 0x2000)\n",
           (unsigned)simulated_odr);

    /* 错误方式演示 */
    printf("\n[错误方式] 直接读-改-写:\n");
    simulated_odr = 0x0000;
    /*
     * simulated_odr |= (1 << 13);  // 非原子! 可能被中断打断
     *
     * 实际执行:
     *   ldr r0, [simulated_odr]   ← 读取 (假设值 0x0000)
     *   -- 此时中断触发，ISR 执行 simulated_odr |= (1 << 5) --
     *   -- ISR 写回: simulated_odr = 0x0020 --
     *   orr r0, r0, #(1 << 13)   ← r0 = 0x2000 (使用旧值!)
     *   str r0, [simulated_odr]   ← 写入 0x2000，覆盖了 ISR 的修改!
     */
    printf("  可能丢失 ISR 的修改!\n");

    printf("\n[正确方式] 使用原子位操作或 BSRR:\n");
    simulated_odr = 0x0000;
    atomic_set_bits_irq(&simulated_odr, (1U << 13));
    printf("  原子设置 bit13: 0x%08X\n", (unsigned)simulated_odr);
    printf("  → 在 STM32 上，推荐使用 GPIOC->BSRR 寄存器实现原子置位/清位\n\n");
}


/**
 * demonstrate_alternatives - 演示替代方案
 *
 * 除了关中断，还有其他实现原子操作的方法。
 */
static void demonstrate_alternatives(void)
{
    printf("=== 替代方案对比 ===\n\n");

    printf("┌─────────────────┬────────────┬─────────────┬───────────────┐\n");
    printf("│ 方案            │ 原子性     │ 中断延迟    │ 适用场景      │\n");
    printf("├─────────────────┼────────────┼─────────────┼───────────────┤\n");
    printf("│ 关中断          │ 是         │ 增加        │ 单核MCU       │\n");
    printf("│ LDREX/STREX     │ 是         │ 不增加      │ 长操作        │\n");
    printf("│ C11 atomic      │ 是         │ 不增加      │ C11编译器     │\n");
    printf("│ Bit-banding     │ 是(1bit)   │ 不增加      │ 单bit标志     │\n");
    printf("│ BSRR寄存器      │ 是(写)     │ 不增加      │ GPIO置/清位   │\n");
    printf("│ 互斥量(RTOS)    │ 是         │ 取决于实现  │ 多任务系统    │\n");
    printf("└─────────────────┴────────────┴─────────────┴───────────────┘\n\n");

    printf("选择建议:\n");
    printf("  1. 操作简单且短 (< 1us)  → 关中断\n");
    printf("  2. 操作较长              → LDREX/STREX 或 RTOS 互斥量\n");
    printf("  3. 单比特标志            → BSRR 或 Bit-banding\n");
    printf("  4. 多任务系统            → RTOS 互斥量/信号量\n\n");
}


/**
 * demonstrate_interrupt_latency - 讨论关中断对延迟的影响
 *
 * 关中断会增加中断延迟，影响实时性。
 * 关中断时间应尽可能短。
 */
static void demonstrate_interrupt_latency(void)
{
    printf("=== 关中断与中断延迟 ===\n\n");

    printf("关中断时间 = 临界区内代码的执行时间\n\n");

    printf("[好] 短临界区 (几个时钟周期):\n");
    printf("  __disable_irq();\n");
    printf("  counter++;           // ~3 条指令, ~3 个周期\n");
    printf("  __enable_irq();\n\n");

    printf("[不好] 长临界区 (可能数百个周期):\n");
    printf("  __disable_irq();\n");
    printf("  for (i = 0; i < 1000; i++) {  // 1000 次循环!\n");
    printf("      buffer[i] = process(data[i]);\n");
    printf("  }\n");
    printf("  __enable_irq();      // 此期间中断完全无法响应\n\n");

    printf("[更好] 只保护必要的部分:\n");
    printf("  for (i = 0; i < 1000; i++) {\n");
    printf("      __disable_irq();\n");
    printf("      uint32_t item = shared_queue[i];  // 只保护读取\n");
    printf("      __enable_irq();\n");
    printf("      buffer[i] = process(item);        // 处理在临界区外\n");
    printf("  }\n\n");

    printf("经验法则: 临界区代码应该在 1 微秒以内完成\n");
    printf("  @ 72MHz: 1us ≈ 72 条指令\n");
    printf("  @ 168MHz: 1us ≈ 168 条指令\n\n");
}


/* ============================================================
 * 5. 主函数
 * ============================================================ */

int main(void)
{
    printf("========================================\n");
    printf("  中断安全与临界区演示 - interrupt-safety.c\n");
    printf("========================================\n\n");

    demonstrate_disable_enable();
    demonstrate_critical_section();
    demonstrate_atomic_add();
    demonstrate_bit_operations();
    demonstrate_alternatives();
    demonstrate_interrupt_latency();

    printf("========================================\n");
    printf("  所有演示完成\n");
    printf("========================================\n");

    return 0;
}
