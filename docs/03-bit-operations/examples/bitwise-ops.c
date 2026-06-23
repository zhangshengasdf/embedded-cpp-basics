/**
 * @file  bitwise-ops.c
 * @brief 位操作宏与常见位操作模式示例
 *
 * 编译: arm-none-eabi-gcc -std=c99 -Wall -Wextra -mcpu=cortex-m3 -mthumb -O2 -c bitwise-ops.c
 */

#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>

/* ============================================================
 * 1. 基础位操作宏
 * ============================================================ */

/** 置位: 将REG的第BIT位置1 */
#define SET_BIT(REG, BIT)     ((REG) |=  (1U << (BIT)))

/** 清位: 将REG的第BIT位清0 */
#define CLR_BIT(REG, BIT)     ((REG) &= ~(1U << (BIT)))

/** 翻转: 将REG的第BIT位取反 */
#define TOG_BIT(REG, BIT)     ((REG) ^=  (1U << (BIT)))

/** 读取: 返回REG的第BIT位的值(0或1) */
#define GET_BIT(REG, BIT)     (((REG) >> (BIT)) & 1U)

/** 测试: 判断REG的第BIT位是否为1 */
#define IS_SET(REG, BIT)      (((REG) & (1U << (BIT))) != 0U)

/** 测试: 判断REG的第BIT位是否为0 */
#define IS_CLR(REG, BIT)      (((REG) & (1U << (BIT))) == 0U)


/* ============================================================
 * 2. 多比特位域操作宏
 * ============================================================ */

/**
 * 写入位域: 将VALUE写入REG的[HIGH:LOW]位
 *
 * 示例: WRITE_FIELD(reg, 7, 4, 0x0A) 将 reg 的 bit[7:4] 设为 0xA
 *
 * 步骤:
 *   1. 构造掩码: ((1U << (HIGH-LOW+1)) - 1) << LOW
 *   2. 清除目标位域
 *   3. 写入新值
 */
#define WRITE_FIELD(REG, HIGH, LOW, VALUE) \
    do { \
        uint32_t _mask = ((1U << ((HIGH) - (LOW) + 1U)) - 1U) << (LOW); \
        (REG) = ((REG) & ~_mask) | \
                (((uint32_t)(VALUE) << (LOW)) & _mask); \
    } while (0)

/**
 * 读取位域: 从REG的[HIGH:LOW]位读取值
 *
 * 示例: uint32_t mode = READ_FIELD(reg, 7, 4);
 */
#define READ_FIELD(REG, HIGH, LOW) \
    (((REG) >> (LOW)) & ((1U << ((HIGH) - (LOW) + 1U)) - 1U))


/* ============================================================
 * 3. 常见位操作模式
 * ============================================================ */

/**
 * 统计32位整数中1的个数 (Brian Kernighan算法)
 *
 * 原理: n & (n-1) 每次清除最低位的1
 * 复杂度: O(其中1的个数)
 */
static uint32_t popcount(uint32_t n)
{
    uint32_t count = 0;
    while (n) {
        n &= (n - 1U);  /* 清除最低位的1 */
        count++;
    }
    return count;
}

/**
 * 找到最低位的1的位置 (从0开始)
 * 返回-1表示没有1
 *
 * 原理: n & (-n) 得到最低位的1，然后计算其位置
 */
static int32_t find_lowest_bit(uint32_t n)
{
    if (n == 0U) {
        return -1;
    }
    /* n & (-n) 或 n & (~n + 1) 得到最低位的1 */
    uint32_t lowest = n & (~n + 1U);
    int32_t pos = 0;
    while (lowest > 1U) {
        lowest >>= 1;
        pos++;
    }
    return pos;
}

/**
 * 循环左移
 *
 * 对于嵌入式开发，循环移位在CRC计算、加密算法中常用
 */
static uint32_t rotate_left(uint32_t value, uint32_t count)
{
    count &= 31U;  /* 取模32，避免未定义行为 */
    if (count == 0U) {
        return value;
    }
    return (value << count) | (value >> (32U - count));
}

/**
 * 循环右移
 */
static uint32_t rotate_right(uint32_t value, uint32_t count)
{
    count &= 31U;
    if (count == 0U) {
        return value;
    }
    return (value >> count) | (value << (32U - count));
}

/**
 * 计算奇偶校验位 (偶校验)
 * 返回1表示有奇数个1，需要补1使其为偶数
 */
static uint32_t parity(uint32_t n)
{
    n ^= (n >> 16);
    n ^= (n >> 8);
    n ^= (n >> 4);
    n ^= (n >> 2);
    n ^= (n >> 1);
    return n & 1U;
}

/**
 * 将整数的第n位设为指定值(0或1)
 */
static uint32_t set_bit_to(uint32_t reg, uint32_t bit, uint32_t value)
{
    return (reg & ~(1U << bit)) | ((value & 1U) << bit);
}


/* ============================================================
 * 4. 测试函数
 * ============================================================ */

static int test_basic_macros(void)
{
    uint32_t reg = 0;

    /* 测试 SET_BIT */
    SET_BIT(reg, 0);
    SET_BIT(reg, 7);
    SET_BIT(reg, 31);
    printf("SET_BIT 0,7,31: 0x%08" PRIX32 " (期望: 0x80000081)\n", reg);
    if (reg != 0x80000081U) return -1;

    /* 测试 CLR_BIT */
    CLR_BIT(reg, 7);
    printf("CLR_BIT 7:      0x%08" PRIX32 " (期望: 0x80000001)\n", reg);
    if (reg != 0x80000001U) return -1;

    /* 测试 TOG_BIT */
    TOG_BIT(reg, 0);  /* 1 -> 0 */
    TOG_BIT(reg, 4);  /* 0 -> 1 */
    printf("TOG_BIT 0,4:    0x%08" PRIX32 " (期望: 0x80000010)\n", reg);
    if (reg != 0x80000010U) return -1;

    /* 测试 GET_BIT */
    printf("GET_BIT 4:      %" PRIu32 " (期望: 1)\n", GET_BIT(reg, 4));
    printf("GET_BIT 0:      %" PRIu32 " (期望: 0)\n", GET_BIT(reg, 0));
    if (GET_BIT(reg, 4) != 1U) return -1;
    if (GET_BIT(reg, 0) != 0U) return -1;

    printf("基本位操作宏测试通过!\n\n");
    return 0;
}

static int test_field_ops(void)
{
    uint32_t reg = 0;

    /* 测试 WRITE_FIELD */
    WRITE_FIELD(reg, 7, 4, 0x0A);  /* bit[7:4] = 0xA = 1010 */
    printf("WRITE_FIELD [7:4]=0xA: 0x%02" PRIX32 " (期望: 0xA0)\n", reg);
    if (reg != 0xA0U) return -1;

    WRITE_FIELD(reg, 3, 0, 0x05);  /* bit[3:0] = 0x5 = 0101 */
    printf("WRITE_FIELD [3:0]=0x5: 0x%02" PRIX32 " (期望: 0xA5)\n", reg);
    if (reg != 0xA5U) return -1;

    /* 测试 READ_FIELD */
    uint32_t high_nibble = READ_FIELD(reg, 7, 4);
    uint32_t low_nibble  = READ_FIELD(reg, 3, 0);
    printf("READ_FIELD [7:4]: 0x%" PRIX32 " (期望: 0xA)\n", high_nibble);
    printf("READ_FIELD [3:0]: 0x%" PRIX32 " (期望: 0x5)\n", low_nibble);
    if (high_nibble != 0xAU) return -1;
    if (low_nibble != 0x5U) return -1;

    /* 测试覆盖写入 */
    WRITE_FIELD(reg, 7, 4, 0x03);  /* 覆盖 [7:4] 为 0x3 */
    printf("覆盖 [7:4]=0x3: 0x%02" PRIX32 " (期望: 0x35)\n", reg);
    if (reg != 0x35U) return -1;

    printf("位域操作宏测试通过!\n\n");
    return 0;
}

static int test_bit_patterns(void)
{
    /* 测试 popcount */
    printf("popcount(0xFF)    = %" PRIu32 " (期望: 8)\n", popcount(0xFF));
    printf("popcount(0x0F0F)  = %" PRIu32 " (期望: 8)\n", popcount(0x0F0F));
    printf("popcount(0)       = %" PRIu32 " (期望: 0)\n", popcount(0));
    printf("popcount(0x80000000) = %" PRIu32 " (期望: 1)\n", popcount(0x80000000U));
    if (popcount(0xFFU) != 8U) return -1;
    if (popcount(0U) != 0U) return -1;

    /* 测试 find_lowest_bit */
    printf("find_lowest_bit(0x10) = %" PRId32 " (期望: 4)\n", find_lowest_bit(0x10));
    printf("find_lowest_bit(0x12) = %" PRId32 " (期望: 1)\n", find_lowest_bit(0x12));
    printf("find_lowest_bit(0)    = %" PRId32 " (期望: -1)\n", find_lowest_bit(0));
    if (find_lowest_bit(0x10U) != 4) return -1;
    if (find_lowest_bit(0x12U) != 1) return -1;

    /* 测试循环移位 */
    printf("rotate_left(0x80000001, 1)  = 0x%08" PRIX32 " (期望: 0x00000003)\n",
           rotate_left(0x80000001U, 1));
    printf("rotate_right(0x00000003, 1) = 0x%08" PRIX32 " (期望: 0x80000001)\n",
           rotate_right(0x00000003U, 1));
    if (rotate_left(0x80000001U, 1) != 0x00000003U) return -1;
    if (rotate_right(0x00000003U, 1) != 0x80000001U) return -1;

    /* 测试奇偶校验 */
    printf("parity(0b1010) = %" PRIu32 " (期望: 0, 偶数个1)\n", parity(0b1010));
    printf("parity(0b1011) = %" PRIu32 " (期望: 1, 奇数个1)\n", parity(0b1011));
    if (parity(0b1010U) != 0U) return -1;
    if (parity(0b1011U) != 1U) return -1;

    /* 测试 set_bit_to */
    uint32_t val = 0xFFU;
    val = set_bit_to(val, 4, 0);  /* 清除第4位 */
    printf("set_bit_to(0xFF, 4, 0) = 0x%02" PRIX32 " (期望: 0xEF)\n", val);
    if (val != 0xEFU) return -1;

    printf("位操作模式测试通过!\n\n");
    return 0;
}


/* ============================================================
 * 5. 模拟寄存器操作
 * ============================================================ */

/* 模拟一个外设寄存器（实际中是 volatile 的内存映射寄存器） */
static uint32_t simulated_cr = 0;

/**
 * 模拟配置外设寄存器
 *
 * 假设寄存器布局:
 *   Bit 0:    使能 (EN)
 *   Bit 1:    中断使能 (IE)
 *   Bit [3:2] 时钟分频 (CLK_DIV): 00=/1, 01=/2, 10=/4, 11=/8
 *   Bit [6:4] 模式选择 (MODE): 0~7
 *   Bit 7:    DMA使能 (DMAEN)
 *   Bit [15:8] 预装载值 (PRELOAD)
 */
static void demo_register_config(void)
{
    printf("=== 模拟寄存器配置演示 ===\n");

    /* 重置寄存器 */
    simulated_cr = 0;
    printf("初始值: 0x%08" PRIX32 "\n", simulated_cr);

    /* 使能外设 */
    SET_BIT(simulated_cr, 0);
    printf("使能后: 0x%08" PRIX32 "\n", simulated_cr);

    /* 设置时钟分频为 /4 (10) */
    WRITE_FIELD(simulated_cr, 3, 2, 0x02);
    printf("CLK_DIV=/4: 0x%08" PRIX32 "\n", simulated_cr);

    /* 设置模式为 5 (101) */
    WRITE_FIELD(simulated_cr, 6, 4, 0x05);
    printf("MODE=5:     0x%08" PRIX32 "\n", simulated_cr);

    /* 设置预装载值为 0xA5 */
    WRITE_FIELD(simulated_cr, 15, 8, 0xA5);
    printf("PRELOAD=0xA5: 0x%08" PRIX32 "\n", simulated_cr);

    /* 读取并验证 */
    printf("\n验证读取:\n");
    printf("  EN      = %" PRIu32 "\n", (uint32_t)GET_BIT(simulated_cr, 0));
    printf("  CLK_DIV = %" PRIu32 "\n", (uint32_t)READ_FIELD(simulated_cr, 3, 2));
    printf("  MODE    = %" PRIu32 "\n", (uint32_t)READ_FIELD(simulated_cr, 6, 4));
    printf("  PRELOAD = 0x%02" PRIX32 "\n", (uint32_t)READ_FIELD(simulated_cr, 15, 8));

    /* 禁用外设 */
    CLR_BIT(simulated_cr, 0);
    printf("禁用后: 0x%08" PRIX32 "\n", simulated_cr);

    printf("\n");
}


/* ============================================================
 * 6. 主函数
 * ============================================================ */

int main(void)
{
    printf("========================================\n");
    printf("  位操作宏与常见模式 示例\n");
    printf("========================================\n\n");

    int result = 0;

    result |= test_basic_macros();
    result |= test_field_ops();
    result |= test_bit_patterns();
    demo_register_config();

    if (result == 0) {
        printf("所有测试通过!\n");
    } else {
        printf("存在失败的测试!\n");
    }

    return result;
}
