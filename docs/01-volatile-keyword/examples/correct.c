/**
 * correct.c - 使用 volatile 的正确示例
 *
 * 本文件展示与 wrong.c 相同的五个场景，但正确使用 volatile。
 * 在 -O2 优化下这些代码行为正确。
 *
 * 编译验证：
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S correct.c -o correct_O2.s
 *
 * 对比 correct_O2.s 和 wrong_O2.s，观察循环中的内存读取次数。
 */

#include <stdint.h>

/* ========================================================================
 * 场景一：定时器寄存器等待（硬件寄存器） —— 正确版本
 *
 * 关键改动：指针声明为 volatile uint32_t *
 *
 * volatile 告诉编译器：*timer_cnt 的值可能在程序控制流之外改变，
 * 每次访问都必须从内存地址 0x40000024 重新读取。
 * ======================================================================== */
void wait_timer_correct(void)
{
    volatile uint32_t *timer_cnt = (volatile uint32_t *)0x40000024;

    /* 现在编译器必须在每次循环中生成 ldr 指令，
     * 从 0x40000024 地址重新读取定时器的值。
     * 当硬件更新寄存器值超过 1000 时，循环正常退出。 */
    while (*timer_cnt < 1000u) {
        /* 等待定时器计数到 1000 */
    }
}

/* ========================================================================
 * 场景二：中断标志等待（ISR 共享变量） —— 正确版本
 *
 * 关键改动：rx_flag 声明为 volatile uint8_t
 *
 * volatile 强制编译器在每次读取 rx_flag 时都从内存加载，
 * 而不是使用缓存在寄存器中的旧值。
 * ======================================================================== */
static volatile uint8_t rx_flag = 0;  /* 正确：volatile */

/* 模拟中断服务程序（实际由硬件触发） */
void USART1_IRQHandler_correct(void)
{
    rx_flag = 1;  /* ISR 中设置标志 */
}

void wait_for_rx_correct(void)
{
    /* 编译器必须在每次循环中从内存读取 rx_flag，
     * 当 ISR 将其设为 1 时，循环会正确退出。 */
    while (rx_flag == 0u) {
        /* 等待串口接收完成 */
    }

    rx_flag = 0;  /* 清除标志 */
}

/* ========================================================================
 * 场景三：主循环中的状态标志 —— 正确版本
 *
 * 关键改动：timer_elapsed 声明为 volatile uint32_t
 * ======================================================================== */
static volatile uint32_t timer_elapsed = 0;  /* 正确：volatile */

/* 定时器中断 */
void TIM2_IRQHandler_correct(void)
{
    timer_elapsed++;
}

void main_loop_correct(void)
{
    while (1) {
        /* 现在编译器每次都从内存读取 timer_elapsed，
         * 当定时器中断增加它时，主循环能正确检测到。 */
        if (timer_elapsed > 0u) {
            /* 切换 LED 状态 */
            /* HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13); */
            timer_elapsed--;
        }
    }
}

/* ========================================================================
 * 场景四：USART 状态寄存器轮询 —— 正确版本
 *
 * 关键改动：sr 和 dr 声明为 volatile uint32_t *
 *
 * 这是嵌入式中最常见的 volatile 用法：指向外设寄存器的指针。
 * ======================================================================== */
#define USART1_SR_ADDR  0x40013800
#define USART1_DR_ADDR  0x40013804
#define USART_SR_TXE    (1u << 7)

void uart_send_byte_correct(uint8_t byte)
{
    volatile uint32_t *sr = (volatile uint32_t *)USART1_SR_ADDR;  /* 正确 */
    volatile uint32_t *dr = (volatile uint32_t *)USART1_DR_ADDR;  /* 正确 */

    /* 每次循环都重新读取 USART 状态寄存器，
     * 当硬件将 TXE 位置位时，循环正确退出。 */
    while (!(*sr & USART_SR_TXE)) {
        /* 等待发送数据寄存器空 */
    }

    *dr = (uint32_t)byte;  /* 写入数据寄存器，触发发送 */
}

/* ========================================================================
 * 场景五：DMA 传输完成检测 —— 正确版本
 *
 * 关键改动：dma_done 声明为 volatile uint32_t
 * ======================================================================== */
static volatile uint32_t dma_done = 0;  /* 正确：volatile */

/* DMA 完成回调（实际由 DMA 中断触发） */
void DMA1_Channel1_IRQHandler_correct(void)
{
    dma_done = 1;
}

void wait_dma_correct(void)
{
    /* 启动 DMA 传输... */
    /* DMA_Start(...); */

    /* 每次循环都从内存读取 dma_done，
     * 当 DMA 中断将其设为 1 时，循环正确退出。 */
    while (dma_done == 0u) {
        /* 等待 DMA 传输完成 */
    }

    dma_done = 0;  /* 清除标志 */
}

/* ========================================================================
 * 最佳实践总结：
 *
 * 1. 所有指向硬件寄存器的指针必须用 volatile 修饰
 * 2. 所有在 ISR 中修改、在主循环中读取的变量必须用 volatile
 * 3. 所有 DMA 缓冲区和完成标志必须用 volatile
 *
 * 推荐写法（在头文件中统一定义寄存器）：
 *
 *   #define REG32(addr) (*(volatile uint32_t *)(addr))
 *   #define TIM2_CNT    REG32(0x40000024)
 *   #define USART1_SR   REG32(0x40013800)
 *
 * 这样既简洁又不会遗漏 volatile。
 * ======================================================================== */
