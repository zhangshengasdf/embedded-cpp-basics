/**
 * @file  memory-barrier.c
 * @brief 内存屏障的必要性与使用演示
 *
 * 演示内容:
 *   1. 没有屏障时的重排问题
 *   2. __sync_synchronize() 完整内存屏障
 *   3. 编译器屏障 vs 硬件屏障
 *   4. ARM DMB/DSB/ISB 的使用场景
 *
 * 编译(主机): gcc -std=c11 -Wall -Wextra -o memory-barrier memory-barrier.c
 * 编译(STM32): arm-none-eabi-gcc -std=c11 -Wall -Wextra -mcpu=cortex-m3 -mthumb -O2 -c memory-barrier.c
 *
 * 查看汇编: arm-none-eabi-gcc -std=c11 -mcpu=cortex-m3 -mthumb -O2 -S memory-barrier.c
 */

#include <stdint.h>
#include <stdio.h>


/* ============================================================
 * 1. 编译器屏障定义
 * ============================================================ */

/**
 * 编译器屏障 (Compiler Barrier)
 *
 * 只阻止编译器重排，不生成任何硬件指令。
 * 在单核 MCU 上，如果只关心编译器重排，这个就够了。
 *
 * "memory" 告诉编译器: 屏障前后都要重新从内存读取所有变量
 */
#define compiler_barrier() __asm__ __volatile__("" ::: "memory")

/**
 * 完整内存屏障 (Full Memory Barrier)
 *
 * 同时阻止编译器和 CPU 重排。
 * 在 ARM 上生成 DMB 指令。
 */
#if defined(__GNUC__)
#define full_memory_barrier() __sync_synchronize()
#else
/* 如果没有 __sync_synchronize，手动实现 */
#define full_memory_barrier() __asm__ __volatile__("dmb" ::: "memory")
#endif


/* ============================================================
 * 2. 重排问题演示
 * ============================================================ */

/* 模拟外设寄存器 */
static volatile uint32_t sim_data_reg    = 0;
static volatile uint32_t sim_control_reg = 0;
static volatile uint32_t sim_status_reg  = 0;

/**
 * demonstrate_reordering_problem - 演示没有屏障时的问题
 *
 * 场景: 配置外设时，必须先写数据寄存器，再写控制寄存器。
 * 没有屏障时，编译器可能重排写入顺序，导致外设读到错误数据。
 */
static void demonstrate_reordering_problem(void)
{
    printf("=== 重排问题演示 ===\n\n");

    /* 错误方式: 没有屏障 */
    printf("[错误方式] 没有内存屏障:\n");
    sim_data_reg = 0x42;          // 写数据
    sim_control_reg = 0x01;       // 写控制（启动传输）
    printf("  数据寄存器: 0x%02X\n", (unsigned)sim_data_reg);
    printf("  控制寄存器: 0x%02X\n", (unsigned)sim_control_reg);
    printf("  问题: 编译器可能重排为先写控制再写数据!\n");
    printf("  → 外设启动时数据还没准备好\n\n");

    /* 正确方式: 使用屏障 */
    printf("[正确方式] 使用内存屏障:\n");
    sim_data_reg = 0x42;          // 写数据
    compiler_barrier();           // 编译器屏障: 确保先写数据
    sim_control_reg = 0x01;       // 写控制（启动传输）
    printf("  数据寄存器: 0x%02X\n", (unsigned)sim_data_reg);
    printf("  控制寄存器: 0x%02X\n", (unsigned)sim_control_reg);
    printf("  → 屏障保证数据在控制之前写入\n\n");
}


/* ============================================================
 * 3. 生产者-消费者模式
 * ============================================================ */

static int data_buffer[4] = {0};
static volatile int data_ready = 0;

/**
 * demonstrate_producer_consumer - 演示生产者-消费者中的屏障
 *
 * 经典场景:
 *   生产者: 写数据 → 设标志
 *   消费者: 读标志 → 读数据
 *
 * 没有屏障时，消费者可能读到旧数据（即使标志已经置位）
 */
static void demonstrate_producer_consumer(void)
{
    printf("=== 生产者-消费者屏障演示 ===\n\n");

    /* --- 没有屏障的版本 --- */
    printf("[无屏障] 生产者-消费者:\n");

    /* 生产者写入 */
    data_buffer[0] = 100;
    data_buffer[1] = 200;
    data_buffer[2] = 300;
    data_buffer[3] = 400;
    /* 问题: 编译器可能把 data_ready=1 移到 data_buffer 写入之前 */
    data_ready = 1;

    /* 消费者读取 */
    if (data_ready) {
        printf("  数据: %d, %d, %d, %d\n",
               data_buffer[0], data_buffer[1],
               data_buffer[2], data_buffer[3]);
        printf("  问题: 编译器重排可能导致消费者看到旧数据!\n\n");
    }

    /* --- 使用屏障的版本 --- */
    printf("[有屏障] 生产者-消费者:\n");

    /* 生产者: 先写数据 */
    data_buffer[0] = 100;
    data_buffer[1] = 200;
    data_buffer[2] = 300;
    data_buffer[3] = 400;

    full_memory_barrier();  /* 确保数据写入在标志设置之前完成 */

    data_ready = 1;  /* 设置标志 */

    /* 消费者: 先读标志 */
    if (data_ready) {

        full_memory_barrier();  /* 确保标志读取在数据读取之前完成 */

        printf("  数据: %d, %d, %d, %d\n",
               data_buffer[0], data_buffer[1],
               data_buffer[2], data_buffer[3]);
        printf("  → 屏障保证数据一定是最新的\n\n");
    }

    data_ready = 0;  /* 重置 */
}


/* ============================================================
 * 4. volatile 与屏障的区别
 * ============================================================ */

static volatile int vol_a = 0;
static volatile int vol_b = 0;
static int normal_a = 0;
static int normal_b = 0;

/**
 * demonstrate_volatile_vs_barrier - 演示 volatile 和屏障的区别
 *
 * volatile: 保证单个变量每次都读写内存，但不保证多个变量之间的顺序
 * 屏障: 保证屏障前后的所有内存访问顺序
 */
static void demonstrate_volatile_vs_barrier(void)
{
    printf("=== volatile vs 内存屏障 ===\n\n");

    /* volatile 变量 */
    printf("[volatile 变量]:\n");
    vol_a = 1;
    vol_b = 2;
    printf("  vol_a = %d, vol_b = %d\n", (int)vol_a, (int)vol_b);
    printf("  volatile 保证每次都读写内存\n");
    printf("  但不保证 vol_a 在 vol_b 之前写入（在多核系统上）\n\n");

    /* 普通变量 + 屏障 */
    printf("[普通变量 + 屏障]:\n");
    normal_a = 1;
    compiler_barrier();       /* 保证 normal_a 在 normal_b 之前写入 */
    normal_b = 2;
    printf("  normal_a = %d, normal_b = %d\n", normal_a, normal_b);
    printf("  编译器屏障保证写入顺序\n\n");

    /* 完整屏障 */
    printf("[完整内存屏障]:\n");
    normal_a = 10;
    full_memory_barrier();    /* 同时保证编译器和 CPU 的顺序 */
    normal_b = 20;
    printf("  normal_a = %d, normal_b = %d\n", normal_a, normal_b);
    printf("  完整屏障同时保证编译器和 CPU 层面的顺序\n\n");
}


/* ============================================================
 * 5. 外设配置中的屏障
 * ============================================================ */

/**
 * demonstrate_peripheral_barrier - 演示外设配置中的屏障使用
 *
 * 常见场景:
 *   1. 先使能时钟，再配置寄存器
 *   2. 先配置寄存器，再触发操作
 *   3. 先触发操作，再等待状态
 */
static void demonstrate_peripheral_barrier(void)
{
    printf("=== 外设配置中的屏障 ===\n\n");

    /* 场景 1: 时钟使能后需要 DSB */
    printf("[场景 1] 时钟使能 + 屏障:\n");
    sim_control_reg = 0x01;  /* 使能时钟 (RCC_APB2ENR) */
    /* 在真实 STM32 上，时钟使能后需要 DSB 确保时钟稳定 */
    /* __DSB(); */
    compiler_barrier();  /* 编译器层面: 确保后续配置在时钟使能之后 */
    sim_data_reg = 0x42;  /* 配置寄存器 */
    printf("  时钟使能 → [屏障] → 配置寄存器\n\n");

    /* 场景 2: 配置完成后触发操作 */
    printf("[场景 2] 配置 + 触发:\n");
    sim_data_reg = 0xFF;  /* 写入数据 */
    compiler_barrier();    /* 确保数据在触发之前写入 */
    sim_control_reg = 0x02; /* 触发操作 (如 ADC 转换) */
    printf("  写数据 → [屏障] → 触发操作\n\n");

    /* 场景 3: 清除中断标志后需要 DSB */
    printf("[场景 3] 清除中断标志:\n");
    sim_status_reg = 0x00;   /* 清除中断标志 */
    /* 在真实 STM32 上，清除中断标志后需要 DSB 确保写入完成 */
    /* __DSB(); */
    full_memory_barrier();   /* 确保清除操作完成 */
    printf("  清除标志 → [DSB] → 继续执行\n");
    printf("  如果没有 DSB，中断可能再次触发\n\n");
}


/* ============================================================
 * 6. 屏障的汇编效果演示
 * ============================================================ */

/**
 * 演示屏障如何影响生成的汇编代码
 *
 * 没有屏障时，编译器可能:
 *   - 合并相邻的写入
 *   - 重排读写的顺序
 *   - 将读取移出循环
 *
 * 有屏障时，编译器必须:
 *   - 按原始顺序生成读写指令
 *   - 不合并、不省略、不重排
 */
static void demonstrate_assembly_effect(void)
{
    printf("=== 屏障的汇编效果 ===\n\n");

    printf("提示: 使用以下命令查看汇编差异:\n\n");
    printf("  arm-none-eabi-gcc -std=c11 -mcpu=cortex-m3 -mthumb -O2 -S \\\n");
    printf("      memory-barrier.c -o memory-barrier.s\n\n");

    printf("在生成的汇编中查找:\n");
    printf("  - 'dmb' 指令 (硬件内存屏障)\n");
    printf("  - 内存访问指令的顺序\n\n");

    /* 确保这些变量不被优化掉 */
    volatile uint32_t a = 1, b = 2, c = 3;

    /* 无屏障: 编译器可能重排 */
    a = 10;
    b = 20;
    c = 30;
    printf("无屏障: a=%u, b=%u, c=%u\n", (unsigned)a, (unsigned)b, (unsigned)c);

    /* 有屏障: 顺序保证 */
    a = 10;
    compiler_barrier();
    b = 20;
    compiler_barrier();
    c = 30;
    printf("有屏障: a=%u, b=%u, c=%u\n\n", (unsigned)a, (unsigned)b, (unsigned)c);
}


/* ============================================================
 * 7. 主函数
 * ============================================================ */

int main(void)
{
    printf("========================================\n");
    printf("  内存屏障演示 - memory-barrier.c\n");
    printf("========================================\n\n");

    demonstrate_reordering_problem();
    demonstrate_producer_consumer();
    demonstrate_volatile_vs_barrier();
    demonstrate_peripheral_barrier();
    demonstrate_assembly_effect();

    printf("========================================\n");
    printf("  所有演示完成\n");
    printf("========================================\n");

    return 0;
}
