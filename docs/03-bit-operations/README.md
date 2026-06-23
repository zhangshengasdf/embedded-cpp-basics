# 第03章 · 位操作与位域

> **目标**: 掌握C语言位操作技巧、位域语法与STM32位带操作，为寄存器级编程打下基础。
>
> **前置知识**: [第02章 · const与static](../02-const-static/)
>
> **本章时长**: 约2.5小时（阅读 + 练习）

---

## TL;DR

位操作是嵌入式编程的**核心技能**。本章从基础位运算符出发，逐步讲解位掩码技术、C语言位域、以及STM32特有的位带(Bit-banding)操作。掌握这些内容后，你将能够直接操控硬件寄存器的任意位。

```c
// 位操作宏 — 嵌入式开发的日常工具
#define SET_BIT(reg, bit)   ((reg) |= (1U << (bit)))
#define CLR_BIT(reg, bit)   ((reg) &= ~(1U << (bit)))
#define TOG_BIT(reg, bit)   ((reg) ^= (1U << (bit)))
#define GET_BIT(reg, bit)   (((reg) >> (bit)) & 1U)

// 位域 — 用结构体描述寄存器
typedef struct {
    uint32_t MODE : 2;   // 模式配置(2位)
    uint32_t CNF  : 2;   // 配置(2位)
    uint32_t      : 28;  // 保留位(28位)
} GPIO_CNF_MODE_t;

// 位带操作 — 原子性保证
#define BITBAND(reg, bit)  ((volatile uint32_t*)(0x42000000 + \
    ((uint32_t)&(reg) - 0x40000000) * 32 + (bit) * 4))
*BITBAND(GPIOC->ODR, 13) = 1;  // 原子设置PC13
```

---

## 1. 位运算符

C语言提供6个位运算符：

| 运算符 | 名称 | 示例 | 说明 |
|--------|------|------|------|
| `&` | 按位与 | `a & b` | 两位都为1时结果为1 |
| `\|` | 按位或 | `a \| b` | 任一位为1时结果为1 |
| `^` | 按位异或 | `a ^ b` | 两位不同时结果为1 |
| `~` | 按位取反 | `~a` | 0变1，1变0 |
| `<<` | 左移 | `a << n` | 左移n位，右侧补0 |
| `>>` | 右移 | `a >> n` | 右移n位（有符号时高位补符号位） |

### 1.1 基本示例

```c
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint8_t a = 0b11001010;  // 0xCA
    uint8_t b = 0b10101100;  // 0xAC

    printf("a & b  = 0x%02X\n", a & b);   // 0x88 = 10001000
    printf("a | b  = 0x%02X\n", a | b);   // 0xEE = 11101110
    printf("a ^ b  = 0x%02X\n", a ^ b);   // 0x66 = 01100110
    printf("~a     = 0x%02X\n", (uint8_t)~a);  // 0x35 = 00110101
    printf("a << 2 = 0x%02X\n", (uint8_t)(a << 2));  // 0x28
    printf("a >> 2 = 0x%02X\n", a >> 2);   // 0x32

    return 0;
}
```

### 1.2 左移与乘法的关系

```c
// 左移n位 等价于 乘以 2^n
uint32_t val = 1;
val <<= 3;   // val = 8 (1 * 2^3)

// 右移n位 等价于 除以 2^n（整数除法）
val >>= 1;   // val = 4 (8 / 2^1)
```

> **注意**: 右移有符号数时，行为是**实现定义**的（可能补符号位，也可能补0）。嵌入式开发中应始终对无符号类型使用移位操作。

---

## 2. 位掩码（Bitmask）技术

位掩码是嵌入式编程中最常用的技巧，用于操作寄存器中的特定位。

### 2.1 常用位操作宏

```c
#include <stdint.h>

/* ---- 单比特操作 ---- */
#define SET_BIT(REG, BIT)     ((REG) |=  (1U << (BIT)))
#define CLR_BIT(REG, BIT)     ((REG) &= ~(1U << (BIT)))
#define TOG_BIT(REG, BIT)     ((REG) ^=  (1U << (BIT)))
#define GET_BIT(REG, BIT)     (((REG) >> (BIT)) & 1U)
#define IS_SET(REG, BIT)      (((REG) & (1U << (BIT))) != 0)
#define IS_CLR(REG, BIT)      (((REG) & (1U << (BIT))) == 0)

/* ---- 多比特操作 ---- */
// 写入位域: 将value写入reg的[high:low]位
#define WRITE_FIELD(REG, HIGH, LOW, VALUE) \
    do { \
        (REG) &= ~(((1U << ((HIGH) - (LOW) + 1)) - 1) << (LOW)); \
        (REG) |= ((VALUE) & ((1U << ((HIGH) - (LOW) + 1)) - 1)) << (LOW); \
    } while (0)

// 读取位域: 从reg的[high:low]位读取值
#define READ_FIELD(REG, HIGH, LOW) \
    (((REG) >> (LOW)) & ((1U << ((HIGH) - (LOW) + 1)) - 1))
```

### 2.2 使用示例

```c
#include <stdint.h>
#include <stdio.h>

/* 假设某寄存器定义:
 *  Bit 7:   使能位 (EN)
 *  Bit 6:4: 模式选择 (MODE, 3位)
 *  Bit 3:2: 预分频器 (PSC, 2位)
 *  Bit 1:0: 时钟源 (CLK, 2位)
 */

#define REG_CR   (*(volatile uint32_t *)0x40010000)

void configure_peripheral(void)
{
    // 使能外设
    SET_BIT(REG_CR, 7);

    // 设置模式为 0b101 (第6:4位)
    WRITE_FIELD(REG_CR, 6, 4, 0x05);

    // 设置预分频器为 0b11 (第3:2位)
    WRITE_FIELD(REG_CR, 3, 2, 0x03);

    // 设置时钟源为 0b01 (第1:0位)
    CLR_BIT(REG_CR, 1);
    SET_BIT(REG_CR, 0);
}
```

### 2.3 掩码设计模式

```c
// 方法1: 直接定义掩码
#define GPIO_PIN_13  (1U << 13)
#define GPIO_PIN_5   (1U << 5)

// 方法2: 使用枚举（推荐，调试友好）
typedef enum {
    GPIO_PIN_0  = (1U << 0),
    GPIO_PIN_1  = (1U << 1),
    GPIO_PIN_13 = (1U << 13),
    GPIO_PIN_14 = (1U << 14),
} GPIO_Pin_t;

// 方法3: 多位掩码
#define GPIO_MODE_MASK   0x03U       // 2位掩码
#define GPIO_MODE_INPUT  0x00U
#define GPIO_MODE_OUTPUT 0x01U
#define GPIO_MODE_AF     0x02U
#define GPIO_MODE_ANALOG 0x03U
```

---

## 3. 位域（Bitfields）

C语言允许在结构体中定义占用特定位数的字段，称为位域。

### 3.1 语法

```c
#include <stdint.h>

typedef struct {
    uint32_t MODE0 : 2;   // Pin 0 模式 (bit 0-1)
    uint32_t CNF0  : 2;   // Pin 0 配置 (bit 2-3)
    uint32_t MODE1 : 2;   // Pin 1 模式 (bit 4-5)
    uint32_t CNF1  : 2;   // Pin 1 配置 (bit 6-7)
    // ... 共可配置16个引脚
    uint32_t reserved : 16; // 保留位 (bit 16-31)
} GPIO_CRL_t;

// 使用位域操作寄存器
static volatile GPIO_CRL_t *const GPIOC_CRL =
    (volatile GPIO_CRL_t *)0x40011000;

void setup_pin(void)
{
    GPIOC_CRL->MODE0 = 0x02;  // 输出模式，2MHz
    GPIOC_CRL->CNF0  = 0x00;  // 通用推挽输出
}
```

### 3.2 位域的内存布局

位域的内存布局是**实现定义**的（编译器决定），这意味着：

```
┌─────────────────────────────────────────────────┐
│            位域布局 (gcc-arm-none-eabi)          │
├─────────────────────────────────────────────────┤
│                                                 │
│  struct { uint32_t a:2; uint32_t b:3; };        │
│                                                 │
│  ┌───┬───┬───┬───┬───┬─────────────────────┐   │
│  │ b2│ b1│ b0│ a1│ a0│  剩余27位(未使用)    │   │
│  └───┴───┴───┴───┴───┴─────────────────────┘   │
│  bit4 bit3 bit2 bit1 bit0                       │
│                                                 │
│  低位在前(LSB first), 与ARM寄存器手册一致        │
│                                                 │
└─────────────────────────────────────────────────┘
```

### 3.3 位域的限制与注意事项

```c
// 1. 不能取地址
struct Flags {
    uint32_t enable : 1;
    uint32_t ready  : 1;
};

struct Flags f;
// uint32_t *p = &f.enable;  // ❌ 编译错误！位域没有独立地址

// 2. 不能跨存储单元
struct Bad {
    uint32_t a : 30;
    uint32_t b : 4;   // 可能跨越32位边界，编译器可能插入填充
};

// 3. 不能定义数组
struct {
    uint32_t bits[4] : 1;  // ❌ 编译错误！位域不能是数组
} bad;

// 4. 布局是实现定义的
// 不同编译器、不同平台的位域布局可能不同
// 嵌入式开发中，务必对照芯片手册验证
```

---

## 4. STM32位带操作（Bit-banding）

### 4.1 什么是位带？

ARM Cortex-M3/M4处理器提供了一种特殊的内存映射机制——**位带（Bit-banding）**，允许对单个比特进行原子读写操作。

```
┌─────────────────────────────────────────────────────────────┐
│                    位带地址映射原理                           │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  位带区 (Bit-band region)          位带别名区 (Alias)        │
│  ┌──────────────────┐              ┌──────────────────┐     │
│  │ 0x40000000       │              │ 0x42000000       │     │
│  │ ┌──────────────┐ │   映射到     │ ┌──────────────┐ │     │
│  │ │ 32位字       │ │  ─────────→  │ │ 32个字       │ │     │
│  │ │ (1个地址)    │ │              │ │ (每个字对应  │ │     │
│  │ └──────────────┘ │              │ │  原字的1位)  │ │     │
│  │ 0x40000004       │              │ └──────────────┘ │     │
│  │ ┌──────────────┐ │   映射到     │ 0x42000080       │     │
│  │ │ 32位字       │ │  ─────────→  │ ┌──────────────┐ │     │
│  │ │ (1个地址)    │ │              │ │ 32个字       │ │     │
│  │ └──────────────┘ │              │ └──────────────┘ │     │
│  └──────────────────┘              └──────────────────┘     │
│                                                             │
│  SRAM位带区: 0x20000000 - 0x200FFFFF → 0x22000000 - 0x23FFFFFC │
│  外设位带区: 0x40000000 - 0x400FFFFF → 0x42000000 - 0x43FFFFFC │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

### 4.2 位带地址计算公式

```
别名地址 = 别名基址 + (字节偏移 × 32) + (比特编号 × 4)

其中:
  外设别名基址 = 0x42000000
  SRAM别名基址 = 0x22000000
  字节偏移     = 目标地址 - 对应位带区基址
```

### 4.3 位带操作宏实现

```c
#include <stdint.h>

/* 外设位带别名地址计算 */
#define PERIPH_BASE       0x40000000U
#define PERIPH_BB_BASE    0x42000000U

#define BITBAND_PERIPH(addr, bit) \
    ((volatile uint32_t *)(PERIPH_BB_BASE + \
        ((uint32_t)(addr) - PERIPH_BASE) * 32U + (uint32_t)(bit) * 4U))

/* SRAM位带别名地址计算 */
#define SRAM_BASE         0x20000000U
#define SRAM_BB_BASE      0x22000000U

#define BITBAND_SRAM(addr, bit) \
    ((volatile uint32_t *)(SRAM_BB_BASE + \
        ((uint32_t)(addr) - SRAM_BASE) * 32U + (uint32_t)(bit) * 4U))
```

### 4.4 位带操作 vs 普通寄存器操作

```c
/* ---- 普通操作（非原子，需要读-改-写） ---- */
// 1. 读取整个寄存器
// 2. 修改目标位
// 3. 写回整个寄存器
// 问题: 如果中断在步骤1和3之间触发并修改了其他位，会造成冲突
GPIOC->ODR |= (1U << 13);   // 读-改-写，非原子

/* ---- 位带操作（原子，单次总线访问） ---- */
// 直接写入别名地址的最低位，硬件自动完成原子操作
*BITBAND_PERIPH(&GPIOC->ODR, 13) = 1;  // 原子设置
*BITBAND_PERIPH(&GPIOC->ODR, 13) = 0;  // 原子清除

/* ---- 或者使用BSRR寄存器（STM32推荐方式） ---- */
GPIOC->BSRR = (1U << 13);       // 原子设置 (Set)
GPIOC->BSRR = (1U << (13+16));  // 原子清除 (Reset)
```

### 4.5 SRAM中的位带应用

```c
#include <stdint.h>

/* 用位带保护标志变量的原子访问 */
static volatile uint32_t flags;

#define FLAG_TX_DONE    0
#define FLAG_RX_READY   1
#define FLAG_ERROR      2

/* 通过位带访问flags的各个位 */
#define TX_DONE_BB   BITBAND_SRAM(&flags, FLAG_TX_DONE)
#define RX_READY_BB  BITBAND_SRAM(&flags, FLAG_RX_READY)
#define ERROR_BB     BITBAND_SRAM(&flags, FLAG_ERROR)

void set_tx_done(void)
{
    *TX_DONE_BB = 1;  // 原子设置，无需关中断
}

void clear_tx_done(void)
{
    *TX_DONE_BB = 0;  // 原子清除
}

int is_tx_done(void)
{
    return *TX_DONE_BB;  // 原子读取
}
```

---

## 5. 代码示例

本章提供三个可运行的代码示例：

| 文件 | 说明 |
|------|------|
| [examples/bitwise-ops.c](examples/bitwise-ops.c) | 位操作宏与常见模式 |
| [examples/bitfields.c](examples/bitfields.c) | 位域语法与内存布局 |
| [examples/bitbanding.c](examples/bitbanding.c) | STM32位带操作演示 |

### 编译命令

```bash
# 编译示例（模拟环境，不依赖硬件）
arm-none-eabi-gcc -std=c99 -Wall -Wextra -mcpu=cortex-m3 -mthumb \
    -O2 -S examples/bitwise-ops.c -o examples/bitwise-ops.s

# 查看生成的汇编，验证位操作指令
arm-none-eabi-gcc -std=c99 -Wall -Wextra -mcpu=cortex-m3 -mthumb \
    -O2 -c examples/bitwise-ops.c -o /dev/null -save-temps
```

---

## 6. STM32实际应用：GPIO寄存器操作

### 6.1 GPIO端口配置寄存器（CRL/CRH）

STM32F1系列的GPIO配置寄存器每个引脚占用4位（MODE[1:0] + CNF[1:0]）：

```
GPIOC->CRL 寄存器 (低8位引脚配置)
┌──────┬──────┬──────┬──────┬──────┬──────┬──────┬──────┐
│ CNF7 │MODE7 │ CNF6 │MODE6 │ CNF5 │MODE5 │ CNF4 │MODE4 │ ... │ CNF0 │MODE0 │
│ [31] │ [30] │ [29] │ [28] │ [27] │ [26] │ [25] │ [24] │ ... │ [3]  │ [2]  │ [1]  │ [0]  │
└──────┴──────┴──────┴──────┴──────┴──────┴──────┴──────┘
  每个引脚占4位: MODE[1:0] + CNF[1:0]
```

### 6.2 使用位操作配置GPIO

```c
#include <stdint.h>

/* STM32F103 GPIO寄存器基址 */
#define GPIOC_BASE  0x40011000U
#define GPIOC_CRL   (*(volatile uint32_t *)(GPIOC_BASE + 0x00))
#define GPIOC_CRH   (*(volatile uint32_t *)(GPIOC_BASE + 0x04))
#define GPIOC_ODR   (*(volatile uint32_t *)(GPIOC_BASE + 0x0C))
#define GPIOC_BSRR  (*(volatile uint32_t *)(GPIOC_BASE + 0x10))

/* GPIO模式定义 */
#define GPIO_MODE_INPUT     0x00U
#define GPIO_MODE_OUTPUT_2M 0x02U
#define GPIO_MODE_OUTPUT_10M 0x01U
#define GPIO_MODE_OUTPUT_50M 0x03U
#define GPIO_CNF_GP_PP      0x00U  // 通用推挽
#define GPIO_CNF_GP_OD      0x01U  // 通用开漏
#define GPIO_CNF_AF_PP      0x02U  // 复用推挽
#define GPIO_CNF_AF_OD      0x03U  // 复用开漏

/* 配置PC13为推挽输出（板载LED） */
void led_init(void)
{
    // PC13 在 CRH 寄存器，引脚13对应的位域是 [23:20]
    uint32_t tmp = GPIOC_CRH;
    tmp &= ~(0xF << 20);                      // 清除 CNF13[1:0] 和 MODE13[1:0]
    tmp |= (GPIO_CNF_GP_PP << 22);            // CNF13 = 00 (通用推挽)
    tmp |= (GPIO_MODE_OUTPUT_2M << 20);        // MODE13 = 10 (输出，2MHz)
    GPIOC_CRH = tmp;
}

/* 点亮LED */
void led_on(void)
{
    GPIOC_BSRR = (1U << 13);       // 原子设置 bit 13
}

/* 熄灭LED */
void led_off(void)
{
    GPIOC_BSRR = (1U << (13 + 16)); // 原子清除 bit 13 (高16位是清除位)
}

/* 翻转LED */
void led_toggle(void)
{
    GPIOC_ODR ^= (1U << 13);       // XOR翻转
}
```

---

## 7. 练习

详见 [exercises/README.md](exercises/README.md)。

### 基础练习（5题）

1. 实现位操作宏：SET_BIT、CLR_BIT、TOG_BIT、GET_BIT
2. 使用掩码提取寄存器中的位域
3. 设计一个函数，统计32位整数中1的个数
4. 实现循环左移和循环右移
5. 使用位操作实现简单的奇偶校验

### 进阶练习（3题）

1. 用位域定义完整的GPIO寄存器结构体
2. 实现通用的位带操作封装
3. 设计一个位图（Bitmap）数据结构

---

## 8. 知识检查清单

完成本章后，你应该能够：

- [ ] 正确使用6个位运算符（`&`、`|`、`^`、`~`、`<<`、`>>`）
- [ ] 编写安全的位操作宏（注意`1U`而非`1`）
- [ ] 使用掩码技术设置、清除、翻转、测试寄存器中的位
- [ ] 使用`WRITE_FIELD`/`READ_FIELD`操作多比特位域
- [ ] 理解C语言位域的语法和内存布局
- [ ] 了解位域的实现定义行为和局限性
- [ ] 理解STM32位带操作的地址映射原理
- [ ] 能够使用BSRR寄存器进行原子位操作
- [ ] 能够配置STM32 GPIO寄存器

---

## 下一章

[第04章 · 内存模型 →](../04-memory-model/)

> 下一章将深入讲解STM32的内存映射、栈与堆的工作原理、以及链接脚本如何控制内存布局。
