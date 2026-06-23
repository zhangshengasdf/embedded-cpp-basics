/**
 * @file  bitbanding.c
 * @brief STM32位带(Bit-banding)操作示例
 *
 * 编译: arm-none-eabi-gcc -std=c99 -Wall -Wextra -mcpu=cortex-m3 -mthumb -O2 -c bitbanding.c
 *
 * 位带操作是ARM Cortex-M3/M4特有的内存映射机制，
 * 允许对单个比特进行原子读写，无需读-改-写序列。
 *
 * 注意: 本示例中的位带地址操作在没有实际硬件的情况下
 *       仅作为代码演示。在真实STM32上运行时，访问位带
 *       别名地址会直接操作对应的硬件寄存器位。
 */

#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>

/* ============================================================
 * 1. 位带地址计算宏
 * ============================================================ */

/**
 * 外设位带区:
 *   带区基址: 0x40000000
 *   别名基址: 0x42000000
 *
 * SRAM位带区:
 *   带区基址: 0x20000000
 *   别名基址: 0x22000000
 *
 * 别名地址公式:
 *   alias = alias_base + (byte_offset * 32) + (bit_number * 4)
 *
 * 其中:
 *   byte_offset = target_addr - region_base
 *   bit_number  = 0~31 (比特在32位字中的位置)
 */

#define PERIPH_BASE       0x40000000U
#define PERIPH_BB_BASE    0x42000000U
#define SRAM_BASE         0x20000000U
#define SRAM_BB_BASE      0x22000000U

/**
 * 计算外设位带别名地址
 *
 * @param reg_addr  外设寄存器的地址 (uint32_t)
 * @param bit       比特编号 (0~31)
 * @return          对应比特的别名地址 (volatile uint32_t*)
 */
#define BITBAND_PERIPH(reg_addr, bit) \
    ((volatile uint32_t *)(PERIPH_BB_BASE + \
        ((uint32_t)(reg_addr) - PERIPH_BASE) * 32U + \
        (uint32_t)(bit) * 4U))

/**
 * 计算SRAM位带别名地址
 *
 * @param var_addr  变量的地址 (uint32_t)
 * @param bit       比特编号 (0~31)
 * @return          对应比特的别名地址 (volatile uint32_t*)
 */
#define BITBAND_SRAM(var_addr, bit) \
    ((volatile uint32_t *)(SRAM_BB_BASE + \
        ((uint32_t)(var_addr) - SRAM_BASE) * 32U + \
        (uint32_t)(bit) * 4U))


/* ============================================================
 * 2. 封装: 更友好的位带操作接口
 * ============================================================ */

/**
 * 位带写入: 原子设置/清除指定比特
 *
 * @param reg   寄存器变量 (必须是volatile)
 * @param bit   比特编号 (0~31)
 * @param val   写入值 (0或1)
 */
#define BB_WRITE_PERIPH(reg, bit, val) \
    (*BITBAND_PERIPH((uint32_t)&(reg), (bit)) = (uint32_t)(val))

#define BB_WRITE_SRAM(reg, bit, val) \
    (*BITBAND_SRAM((uint32_t)&(reg), (bit)) = (uint32_t)(val))

/**
 * 位带读取: 原子读取指定比特
 *
 * @param reg   寄存器变量
 * @param bit   比特编号 (0~31)
 * @return      比特值 (0或1)
 */
#define BB_READ_PERIPH(reg, bit) \
    (*BITBAND_PERIPH((uint32_t)&(reg), (bit)))

#define BB_READ_SRAM(reg, bit) \
    (*BITBAND_SRAM((uint32_t)&(reg), (bit)))


/* ============================================================
 * 3. 模拟STM32寄存器 (用于演示，实际中是硬件寄存器)
 * ============================================================ */

/* 模拟GPIOC寄存器组 */
typedef struct {
    volatile uint32_t CRL;    /* 0x00: 端口配置低寄存器 */
    volatile uint32_t CRH;    /* 0x04: 端口配置高寄存器 */
    volatile uint32_t IDR;    /* 0x08: 端口输入数据寄存器 */
    volatile uint32_t ODR;    /* 0x0C: 端口输出数据寄存器 */
    volatile uint32_t BSRR;   /* 0x10: 端口位设置/清除寄存器 */
    volatile uint32_t BRR;    /* 0x14: 端口位清除寄存器 */
    volatile uint32_t LCKR;   /* 0x18: 端口配置锁定寄存器 */
} GPIO_TypeDef;

/* 模拟GPIOC (在真实硬件上: #define GPIOC ((GPIO_TypeDef *)0x40011000)) */
static GPIO_TypeDef gpio_c_sim = {0};
#define GPIOC  (&gpio_c_sim)

/* 模拟SRAM中的标志变量 */
static volatile uint32_t sram_flags = 0;

/* 标志位定义 */
#define FLAG_LED_STATE   0   /* LED状态 */
#define FLAG_BTN_PRESSED 1   /* 按钮按下 */
#define FLAG_UART_TXRDY  2   /* UART发送就绪 */
#define FLAG_ERROR       3   /* 错误标志 */
#define FLAG_COUNT       4   /* 计数器溢出 */


/* ============================================================
 * 4. 地址计算演示
 * ============================================================ */

static void demo_address_calc(void)
{
    printf("=== 位带地址计算演示 ===\n\n");

    /* 示例: GPIOC->ODR 的地址 (在真实硬件上是 0x4001100C) */
    uint32_t odr_addr = 0x4001100CU;

    printf("GPIOC->ODR 地址: 0x%08" PRIX32 "\n", odr_addr);
    printf("\n各比特的位带别名地址:\n");

    for (int bit = 0; bit < 32; bit++) {
        uint32_t alias = PERIPH_BB_BASE +
                         (odr_addr - PERIPH_BASE) * 32U +
                         (uint32_t)bit * 4U;
        printf("  ODR[%2d] -> 别名地址 0x%08" PRIX32 "\n", bit, alias);
    }

    /* 验证公式 */
    printf("\n验证: ODR[0]  别名 = 0x%08" PRIX32 "\n",
           (uint32_t)(uintptr_t)BITBAND_PERIPH(odr_addr, 0));
    printf("验证: ODR[13] 别名 = 0x%08" PRIX32 "\n",
           (uint32_t)(uintptr_t)BITBAND_PERIPH(odr_addr, 13));
    printf("验证: ODR[31] 别名 = 0x%08" PRIX32 "\n",
           (uint32_t)(uintptr_t)BITBAND_PERIPH(odr_addr, 31));
    printf("\n");
}


/* ============================================================
 * 5. 位带操作 vs 普通操作对比
 * ============================================================ */

/**
 * 普通方式: 读-改-写 (非原子)
 *
 * 编译器生成的指令序列:
 *   LDR  r0, [r1]     ; 读取寄存器
 *   ORR  r0, r0, #N   ; 修改目标位
 *   STR  r0, [r1]     ; 写回寄存器
 *
 * 问题: 如果中断在LDR和STR之间触发并修改了同一寄存器的其他位,
 *        中断的修改会被覆盖!
 */
static void normal_set_bit(volatile uint32_t *reg, uint32_t bit)
{
    *reg |= (1U << bit);
}

static void normal_clr_bit(volatile uint32_t *reg, uint32_t bit)
{
    *reg &= ~(1U << bit);
}

/**
 * 位带方式: 原子操作
 *
 * 编译器生成的指令序列:
 *   MOV  r2, #1       ; 准备写入值
 *   STR  r2, [r0]     ; 写入别名地址 (单条总线事务)
 *
 * 优势: 只需一次总线访问，硬件保证原子性
 */
static void bb_set_bit(volatile uint32_t *reg, uint32_t bit)
{
    *BITBAND_PERIPH((uint32_t)(uintptr_t)reg, bit) = 1U;
}

static void bb_clr_bit(volatile uint32_t *reg, uint32_t bit)
{
    *BITBAND_PERIPH((uint32_t)(uintptr_t)reg, bit) = 0U;
}


/* ============================================================
 * 6. BSRR寄存器 — STM32推荐的原子操作方式
 * ============================================================ */

/**
 * STM32的BSRR寄存器提供了另一种原子位操作方式:
 *
 *   BSRR[0:15]  - 置位掩码: 写1置位，写0无影响
 *   BSRR[16:31] - 清位掩码: 写1清位，写0无影响
 *
 * 优点:
 *   - 原子操作 (硬件保证)
 *   - 不需要位带地址计算
 *   - 所有Cortex-M系列都支持
 *
 * 缺点:
 *   - 只能写，不能读
 *   - 只适用于ODR寄存器
 */
static void bsrr_demo(void)
{
    printf("=== BSRR寄存器原子操作演示 ===\n\n");

    GPIOC->ODR = 0;
    printf("初始 ODR = 0x%08" PRIX32 "\n", GPIOC->ODR);

    /* 设置 bit 13 (LED on) */
    GPIOC->BSRR = (1U << 13);
    printf("设置 bit 13: ODR = 0x%08" PRIX32 "\n", GPIOC->ODR);

    /* 设置 bit 5 */
    GPIOC->BSRR = (1U << 5);
    printf("设置 bit 5:  ODR = 0x%08" PRIX32 "\n", GPIOC->ODR);

    /* 清除 bit 13 (LED off) - 使用高16位 */
    GPIOC->BSRR = (1U << (13 + 16));
    printf("清除 bit 13: ODR = 0x%08" PRIX32 "\n", GPIOC->ODR);

    /* 同时设置和清除不同位 */
    GPIOC->BSRR = (1U << 3) | (1U << (5 + 16));
    printf("同时设置 bit3, 清除 bit5: ODR = 0x%08" PRIX32 "\n", GPIOC->ODR);

    printf("\n");
}


/* ============================================================
 * 7. SRAM位带应用: 标志变量的原子访问
 * ============================================================ */

static void sram_bitband_demo(void)
{
    printf("=== SRAM位带操作: 标志变量 ===\n\n");

    sram_flags = 0;

    /* 通过位带设置各个标志 */
    printf("设置 LED_STATE 标志...\n");
    *BITBAND_SRAM((uint32_t)(uintptr_t)&sram_flags, FLAG_LED_STATE) = 1U;
    printf("  flags = 0x%08" PRIX32 ", LED_STATE = %" PRIu32 "\n",
           sram_flags, (uint32_t)BB_READ_SRAM(sram_flags, FLAG_LED_STATE));

    printf("设置 UART_TXRDY 标志...\n");
    *BITBAND_SRAM((uint32_t)(uintptr_t)&sram_flags, FLAG_UART_TXRDY) = 1U;
    printf("  flags = 0x%08" PRIX32 ", UART_TXRDY = %" PRIu32 "\n",
           sram_flags, (uint32_t)BB_READ_SRAM(sram_flags, FLAG_UART_TXRDY));

    printf("清除 LED_STATE 标志...\n");
    *BITBAND_SRAM((uint32_t)(uintptr_t)&sram_flags, FLAG_LED_STATE) = 0U;
    printf("  flags = 0x%08" PRIX32 ", LED_STATE = %" PRIu32 "\n",
           sram_flags, (uint32_t)BB_READ_SRAM(sram_flags, FLAG_LED_STATE));

    printf("设置 ERROR 标志...\n");
    *BITBAND_SRAM((uint32_t)(uintptr_t)&sram_flags, FLAG_ERROR) = 1U;
    printf("  flags = 0x%08" PRIX32 "\n", sram_flags);

    /* 显示所有标志状态 */
    printf("\n所有标志状态:\n");
    printf("  LED_STATE   = %" PRIu32 "\n", (uint32_t)BB_READ_SRAM(sram_flags, FLAG_LED_STATE));
    printf("  BTN_PRESSED = %" PRIu32 "\n", (uint32_t)BB_READ_SRAM(sram_flags, FLAG_BTN_PRESSED));
    printf("  UART_TXRDY  = %" PRIu32 "\n", (uint32_t)BB_READ_SRAM(sram_flags, FLAG_UART_TXRDY));
    printf("  ERROR       = %" PRIu32 "\n", (uint32_t)BB_READ_SRAM(sram_flags, FLAG_ERROR));
    printf("  COUNT       = %" PRIu32 "\n", (uint32_t)BB_READ_SRAM(sram_flags, FLAG_COUNT));

    printf("\n");
}


/* ============================================================
 * 8. 性能对比演示
 * ============================================================ */

static void performance_comparison(void)
{
    printf("=== 操作方式对比 ===\n\n");

    uint32_t reg = 0x00000000U;

    printf("+----------------------+------------------------------------------+\n");
    printf("| 操作方式             | 特点                                      |\n");
    printf("+----------------------+------------------------------------------+\n");
    printf("| reg |= (1<<bit)      | 读-改-写，非原子，可能被中断打断          |\n");
    printf("| reg &= ~(1<<bit)     | 需要3条指令(LDR/ORR/STR)                 |\n");
    printf("+----------------------+------------------------------------------+\n");
    printf("| BSRR = (1<<bit)      | 原子操作，单条STR指令                     |\n");
    printf("| BSRR = (1<<(b+16))   | 只能用于ODR寄存器                         |\n");
    printf("+----------------------+------------------------------------------+\n");
    printf("| *BB_ALIAS = 1        | 原子操作，任意寄存器位可用                 |\n");
    printf("| *BB_ALIAS = 0        | 需要计算别名地址，有地址范围限制           |\n");
    printf("+----------------------+------------------------------------------+\n");

    printf("\n推荐优先级:\n");
    printf("  1. BSRR寄存器 - 最简单、最常用 (STM32推荐)\n");
    printf("  2. 位带操作   - 适用于非ODR寄存器或SRAM标志\n");
    printf("  3. 读-改-写   - 仅在关中断保护下使用\n\n");

    /* 演示不同方式设置同一个位 */
    printf("设置 bit 13 的三种方式:\n\n");

    /* 方式1: 读-改-写 */
    reg = 0;
    normal_set_bit(&reg, 13);
    printf("方式1 (读-改-写):  reg = 0x%08" PRIX32 "\n", reg);

    /* 方式2: BSRR */
    GPIOC->ODR = 0;
    GPIOC->BSRR = (1U << 13);
    printf("方式2 (BSRR):     ODR = 0x%08" PRIX32 "\n", GPIOC->ODR);

    /* 方式3: 位带 */
    GPIOC->ODR = 0;
    bb_set_bit(&GPIOC->ODR, 13);
    printf("方式3 (位带):     ODR = 0x%08" PRIX32 "\n", GPIOC->ODR);

    (void)reg;  /* 避免未使用警告 */
    printf("\n");
}


/* ============================================================
 * 9. 主函数
 * ============================================================ */

int main(void)
{
    printf("========================================\n");
    printf("  STM32位带(Bit-banding)操作 示例\n");
    printf("========================================\n\n");

    demo_address_calc();
    bsrr_demo();
    sram_bitband_demo();
    performance_comparison();

    printf("所有演示完成!\n");
    return 0;
}
