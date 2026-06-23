/**
 * @file  bitfields.c
 * @brief C语言位域语法、内存布局与使用示例
 *
 * 编译: arm-none-eabi-gcc -std=c99 -Wall -Wextra -mcpu=cortex-m3 -mthumb -O2 -c bitfields.c
 *
 * 注意: 位域的内存布局是**实现定义**的，以下示例基于 gcc-arm-none-eabi。
 *       在其他编译器或平台上，布局可能不同。
 */

#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stddef.h>

/* ============================================================
 * 1. GPIO配置寄存器位域定义 (STM32F1风格)
 * ============================================================ */

/**
 * GPIO端口配置寄存器低位 (CRL) — 配置 Pin 0~7
 *
 * 每个引脚占4位: MODE[1:0] + CNF[1:0]
 *
 * MODE[1:0]:
 *   00 - 输入模式(复位后默认)
 *   01 - 输出模式, 最大10MHz
 *   10 - 输出模式, 最大2MHz
 *   11 - 输出模式, 最大50MHz
 *
 * CNF[1:0] (在输出模式下):
 *   00 - 通用推挽输出
 *   01 - 通用开漏输出
 *   10 - 复用推挽输出
 *   11 - 复用开漏输出
 *
 * CNF[1:0] (在输入模式下):
 *   00 - 模拟输入
 *   01 - 浮空输入
 *   10 - 上拉/下拉输入
 *   11 - 保留
 */

/* 单个引脚的配置位域 (4位) */
typedef struct {
    uint32_t MODE : 2;  /* 模式选择 */
    uint32_t CNF  : 2;  /* 配置选择 */
} Pin_Config_t;

/* GPIO CRL 寄存器 (Pin 0~7) */
typedef struct {
    uint32_t pin0 : 4;   /* Pin 0 配置 */
    uint32_t pin1 : 4;   /* Pin 1 配置 */
    uint32_t pin2 : 4;   /* Pin 2 配置 */
    uint32_t pin3 : 4;   /* Pin 3 配置 */
    uint32_t pin4 : 4;   /* Pin 4 配置 */
    uint32_t pin5 : 4;   /* Pin 5 配置 */
    uint32_t pin6 : 4;   /* Pin 6 配置 */
    uint32_t pin7 : 4;   /* Pin 7 配置 */
} GPIO_CRL_t;

/* GPIO CRH 寄存器 (Pin 8~15) */
typedef struct {
    uint32_t pin8  : 4;  /* Pin 8 配置 */
    uint32_t pin9  : 4;  /* Pin 9 配置 */
    uint32_t pin10 : 4;  /* Pin 10 配置 */
    uint32_t pin11 : 4;  /* Pin 11 配置 */
    uint32_t pin12 : 4;  /* Pin 12 配置 */
    uint32_t pin13 : 4;  /* Pin 13 配置 */
    uint32_t pin14 : 4;  /* Pin 14 配置 */
    uint32_t pin15 : 4;  /* Pin 15 配置 */
} GPIO_CRH_t;


/* ============================================================
 * 2. 状态寄存器位域定义
 * ============================================================ */

/**
 * 假设的外设状态寄存器 (SR)
 *
 * Bit 0:    BUSY      - 忙标志
 * Bit 1:    TX_EMPTY  - 发送缓冲区空
 * Bit 2:    RX_FULL   - 接收缓冲区满
 * Bit 3:    ERROR     - 错误标志
 * Bit [7:4] ERROR_CODE - 错误代码
 * Bit [15:8] COUNT     - 数据计数
 * Bit [31:16] reserved
 */
typedef struct {
    volatile uint32_t busy       : 1;
    volatile uint32_t tx_empty   : 1;
    volatile uint32_t rx_full    : 1;
    volatile uint32_t error      : 1;
    volatile uint32_t error_code : 4;
    volatile uint32_t count      : 8;
    uint32_t          reserved   : 16;
} Status_Register_t;


/* ============================================================
 * 3. 紧凑的数据结构 (节省内存)
 * ============================================================ */

/**
 * 日期结构体 — 使用位域压缩存储
 *
 * 不使用位域: 3 × 4字节 = 12字节 (带对齐可能更多)
 * 使用位域:   总共5字节 (实际占8字节，因对齐)
 */
typedef struct {
    uint32_t year  : 12;  /* 年份: 0~4095 */
    uint32_t month : 4;   /* 月份: 1~12 */
    uint32_t day   : 5;   /* 日期: 1~31 */
    uint32_t hour  : 5;   /* 小时: 0~23 */
    uint32_t min   : 6;   /* 分钟: 0~59 */
    uint32_t sec   : 6;   /* 秒:   0~59 */
} Compact_DateTime_t;

/**
 * 对比: 不使用位域的日期结构体
 */
typedef struct {
    uint16_t year;
    uint8_t  month;
    uint8_t  day;
    uint8_t  hour;
    uint8_t  min;
    uint8_t  sec;
} Plain_DateTime_t;


/* ============================================================
 * 4. 测试函数
 * ============================================================ */

static int test_sizeof(void)
{
    printf("=== 结构体大小对比 ===\n");
    printf("sizeof(GPIO_CRL_t)        = %zu 字节\n", sizeof(GPIO_CRL_t));
    printf("sizeof(GPIO_CRH_t)        = %zu 字节\n", sizeof(GPIO_CRH_t));
    printf("sizeof(Status_Register_t) = %zu 字节\n", sizeof(Status_Register_t));
    printf("sizeof(Compact_DateTime_t)= %zu 字节\n", sizeof(Compact_DateTime_t));
    printf("sizeof(Plain_DateTime_t)  = %zu 字节\n", sizeof(Plain_DateTime_t));
    printf("\n");

    /* GPIO_CRL_t 应该是4字节 (32位) */
    if (sizeof(GPIO_CRL_t) != 4U) {
        printf("错误: GPIO_CRL_t 大小不是4字节!\n");
        return -1;
    }

    /* Status_Register_t 应该是4字节 (32位) */
    if (sizeof(Status_Register_t) != 4U) {
        printf("错误: Status_Register_t 大小不是4字节!\n");
        return -1;
    }

    printf("大小检查通过!\n\n");
    return 0;
}

static int test_gpio_bitfield(void)
{
    printf("=== GPIO位域测试 ===\n");

    /* 创建一个GPIO CRL寄存器 */
    GPIO_CRL_t crl;
    uint32_t *raw = (uint32_t *)&crl;

    /* 初始化为0 */
    *raw = 0;

    /* 配置 Pin 0: 输出模式2MHz + 通用推挽 */
    crl.pin0 = 0x02;  /* MODE=10(2MHz), CNF=00(推挽) = 0010 */
    printf("配置 pin0=0x02 后, raw=0x%08" PRIX32 "\n", *raw);

    /* 验证 pin0 占据 bit[3:0] */
    if ((*raw & 0x0FU) != 0x02U) {
        printf("错误: pin0 位置不正确!\n");
        return -1;
    }

    /* 配置 Pin 7: 输出模式50MHz + 复用推挽 */
    crl.pin7 = 0x0B;  /* MODE=11(50MHz), CNF=10(复用推挽) = 1011 */
    printf("配置 pin7=0x0B 后, raw=0x%08" PRIX32 "\n", *raw);

    /* 验证 pin7 占据 bit[31:28] */
    if ((*raw >> 28) != 0x0BU) {
        printf("错误: pin7 位置不正确!\n");
        return -1;
    }

    /* 配置 Pin 3: 输入模式 + 浮空输入 */
    crl.pin3 = 0x04;  /* MODE=00(输入), CNF=01(浮空) = 0100 */
    printf("配置 pin3=0x04 后, raw=0x%08" PRIX32 "\n", *raw);

    /* 读取并验证 */
    printf("pin0 = 0x%" PRIX32 " (期望: 0x2)\n", (uint32_t)crl.pin0);
    printf("pin3 = 0x%" PRIX32 " (期望: 0x4)\n", (uint32_t)crl.pin3);
    printf("pin7 = 0x%" PRIX32 " (期望: 0xB)\n", (uint32_t)crl.pin7);

    if (crl.pin0 != 0x02U) return -1;
    if (crl.pin3 != 0x04U) return -1;
    if (crl.pin7 != 0x0BU) return -1;

    printf("GPIO位域测试通过!\n\n");
    return 0;
}

static int test_status_register(void)
{
    printf("=== 状态寄存器位域测试 ===\n");

    Status_Register_t sr;
    uint32_t *raw = (uint32_t *)&sr;

    /* 初始化 */
    *raw = 0;

    /* 设置各字段 */
    sr.busy = 1;
    sr.tx_empty = 1;
    sr.error = 1;
    sr.error_code = 0x05;
    sr.count = 42;

    printf("设置后 raw = 0x%08" PRIX32 "\n", *raw);
    printf("busy       = %" PRIu32 " (期望: 1)\n", (uint32_t)sr.busy);
    printf("tx_empty   = %" PRIu32 " (期望: 1)\n", (uint32_t)sr.tx_empty);
    printf("rx_full    = %" PRIu32 " (期望: 0)\n", (uint32_t)sr.rx_full);
    printf("error      = %" PRIu32 " (期望: 1)\n", (uint32_t)sr.error);
    printf("error_code = %" PRIu32 " (期望: 5)\n", (uint32_t)sr.error_code);
    printf("count      = %" PRIu32 " (期望: 42)\n", (uint32_t)sr.count);

    if (sr.busy != 1U) return -1;
    if (sr.tx_empty != 1U) return -1;
    if (sr.rx_full != 0U) return -1;
    if (sr.error != 1U) return -1;
    if (sr.error_code != 5U) return -1;
    if (sr.count != 42U) return -1;

    /* 修改字段 */
    sr.error = 0;
    sr.error_code = 0;
    sr.count = 100;

    printf("\n修改后:\n");
    printf("error      = %" PRIu32 " (期望: 0)\n", (uint32_t)sr.error);
    printf("error_code = %" PRIu32 " (期望: 0)\n", (uint32_t)sr.error_code);
    printf("count      = %" PRIu32 " (期望: 100)\n", (uint32_t)sr.count);

    if (sr.error != 0U) return -1;
    if (sr.count != 100U) return -1;

    printf("状态寄存器位域测试通过!\n\n");
    return 0;
}

static int test_compact_datetime(void)
{
    printf("=== 紧凑日期时间测试 ===\n");

    Compact_DateTime_t dt = {0};

    /* 设置日期时间: 2025-06-22 14:30:45 */
    dt.year  = 2025;
    dt.month = 6;
    dt.day   = 22;
    dt.hour  = 14;
    dt.min   = 30;
    dt.sec   = 45;

    printf("日期: %04u-%02u-%02u %02u:%02u:%02u\n",
           (unsigned)dt.year, (unsigned)dt.month, (unsigned)dt.day, (unsigned)dt.hour, (unsigned)dt.min, (unsigned)dt.sec);

    if (dt.year != 2025U) return -1;
    if (dt.month != 6U) return -1;
    if (dt.day != 22U) return -1;
    if (dt.hour != 14U) return -1;
    if (dt.min != 30U) return -1;
    if (dt.sec != 45U) return -1;

    printf("紧凑日期时间测试通过!\n\n");
    return 0;
}

static void demo_memory_layout(void)
{
    printf("=== 位域内存布局演示 ===\n\n");

    GPIO_CRL_t crl;
    uint32_t *raw = (uint32_t *)&crl;

    /* 只设置 pin0 */
    *raw = 0;
    crl.pin0 = 0x0F;
    printf("pin0=0x0F: raw = 0x%08" PRIX32 "  (期望低4位为0xF)\n", *raw);

    /* 只设置 pin1 */
    *raw = 0;
    crl.pin1 = 0x0F;
    printf("pin1=0x0F: raw = 0x%08" PRIX32 "  (期望 bit[7:4] 为 0xF)\n", *raw);

    /* 只设置 pin7 */
    *raw = 0;
    crl.pin7 = 0x0F;
    printf("pin7=0x0F: raw = 0x%08" PRIX32 "  (期望 bit[31:28] 为 0xF)\n", *raw);

    printf("\n结论: gcc-arm-none-eabi 中位域从低位到高位排列 (LSB first)\n");
    printf("      与ARM寄存器手册中的位定义一致。\n\n");
}

static void demo_bitfield_limitations(void)
{
    printf("=== 位域的局限性 ===\n\n");

    printf("1. 不能取地址:\n");
    printf("   Status_Register_t sr;\n");
    printf("   // uint32_t *p = &sr.error;  // 编译错误!\n\n");

    printf("2. 不能使用 sizeof:\n");
    printf("   // sizeof(sr.error)  // 编译错误!\n\n");

    printf("3. 布局是实现定义的:\n");
    printf("   - 不同编译器可能有不同的位域排列顺序\n");
    printf("   - 填充和对齐规则因编译器而异\n");
    printf("   - 不要假设位域在内存中的精确布局\n\n");

    printf("4. 不支持数组:\n");
    printf("   // struct { uint32_t bits[4] : 1; } bad;  // 编译错误!\n\n");

    printf("5. 不能跨存储单元:\n");
    printf("   // 如果位域超出当前存储单元，编译器会插入填充\n\n");

    printf("6. volatile 需要逐字段标记:\n");
    printf("   typedef struct {\n");
    printf("       volatile uint32_t field1 : 4;  // 每个字段都需要 volatile\n");
    printf("       volatile uint32_t field2 : 4;\n");
    printf("   } reg_t;\n\n");
}


/* ============================================================
 * 5. 主函数
 * ============================================================ */

int main(void)
{
    printf("========================================\n");
    printf("  位域(Bitfields)语法与使用 示例\n");
    printf("========================================\n\n");

    int result = 0;

    result |= test_sizeof();
    result |= test_gpio_bitfield();
    result |= test_status_register();
    result |= test_compact_datetime();
    demo_memory_layout();
    demo_bitfield_limitations();

    if (result == 0) {
        printf("所有测试通过!\n");
    } else {
        printf("存在失败的测试!\n");
    }

    return result;
}
