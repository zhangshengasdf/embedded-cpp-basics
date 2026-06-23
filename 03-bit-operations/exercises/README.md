# 第03章 · 练习

> 完成以下练习，巩固位操作与位域的知识。
> 所有代码应符合C99标准，使用 `arm-none-eabi-gcc` 编译。

---

## 基础练习

### 练习 1: 实现位操作宏

实现以下位操作宏，并编写测试代码验证：

```c
#define SET_BIT(REG, BIT)     /* 将REG的第BIT位置1 */
#define CLR_BIT(REG, BIT)     /* 将REG的第BIT位清0 */
#define TOG_BIT(REG, BIT)     /* 将REG的第BIT位取反 */
#define GET_BIT(REG, BIT)     /* 返回REG的第BIT位 (0或1) */
#define IS_SET(REG, BIT)      /* 判断REG的第BIT位是否为1 */
```

**要求**:
- 宏参数必须加括号保护，避免运算符优先级问题
- 使用 `1U` 而非 `1`，避免有符号整数溢出
- 编写 `main()` 函数测试所有宏

**提示**:
```c
// 错误示例 — 缺少括号
#define SET_BIT(REG, BIT)  REG |= 1 << BIT

// 正确示例
#define SET_BIT(REG, BIT)  ((REG) |= (1U << (BIT)))
```

---

### 练习 2: 提取寄存器位域

编写一个函数 `read_field`，从32位寄存器中提取指定位域的值：

```c
/**
 * 从reg的[high:low]位提取值
 * @param reg   寄存器值
 * @param high  位域高位 (0~31)
 * @param low   位域低位 (0~31)
 * @return      提取的位域值
 */
uint32_t read_field(uint32_t reg, uint32_t high, uint32_t low);
```

**测试用例**:
```c
read_field(0xA5B6C7D8, 15, 8)  // 应返回 0xC7
read_field(0xFFFFFFFF, 3, 0)   // 应返回 0xF
read_field(0x00000000, 7, 4)   // 应返回 0x0
```

**提示**:
- 先右移 `low` 位
- 再与掩码 `(1U << (high - low + 1)) - 1` 做按位与

---

### 练习 3: 统计1的个数

实现函数 `popcount`，统计32位无符号整数中二进制1的个数。

**要求**:
- 实现两个版本：
  - 版本A: 循环检查每一位
  - 版本B: 使用 `n & (n - 1)` 技巧（Brian Kernighan算法）

**测试用例**:
```c
popcount(0)          // 0
popcount(1)          // 1
popcount(0xFF)       // 8
popcount(0xFFFFFFFF) // 32
popcount(0x55555555) // 16
```

**提示 — Brian Kernighan算法**:
```c
while (n) {
    n &= (n - 1);  // 每次清除最低位的1
    count++;
}
```

---

### 练习 4: 循环移位

实现循环左移 `rotl32` 和循环右移 `rotr32`：

```c
/**
 * 32位循环左移
 * @param value  待移位的值
 * @param count  移位次数 (0~31)
 * @return       循环左移后的值
 */
uint32_t rotl32(uint32_t value, uint32_t count);

/**
 * 32位循环右移
 */
uint32_t rotr32(uint32_t value, uint32_t count);
```

**测试用例**:
```c
rotl32(0x80000001, 1)  // 0x00000003
rotr32(0x00000003, 1)  // 0x80000001
rotl32(0x00000001, 31) // 0x80000000
rotl32(0x12345678, 4)  // 0x23456781
```

**提示**:
- 首先将 `count` 对32取模，防止未定义行为
- 循环左移: `(value << count) | (value >> (32 - count))`

---

### 练习 5: 奇偶校验

实现函数 `parity`，计算偶校验位：

```c
/**
 * 计算偶校验位
 * @param n  输入值
 * @return   1表示有奇数个1（需要补1），0表示有偶数个1
 */
uint32_t parity(uint32_t n);
```

**测试用例**:
```c
parity(0b1010)    // 0 (偶数个1)
parity(0b1011)    // 1 (奇数个1)
parity(0b1111)    // 0 (偶数个1)
parity(0b111)     // 1 (奇数个1)
```

**提示 — 折叠异或法**:
```c
n ^= (n >> 16);
n ^= (n >> 8);
n ^= (n >> 4);
n ^= (n >> 2);
n ^= (n >> 1);
return n & 1U;
```

---

## 进阶练习

### 练习 6: 位域定义GPIO寄存器

使用C语言位域定义完整的STM32F1 GPIO寄存器结构体：

```c
typedef struct {
    /* 你需要定义以下寄存器的位域: */
    /* CRL  (0x00): Pin 0~7 配置，每个引脚4位 (MODE + CNF) */
    /* CRH  (0x04): Pin 8~15 配置，每个引脚4位 */
    /* IDR  (0x08): 输入数据，每个引脚1位 */
    /* ODR  (0x0C): 输出数据，每个引脚1位 */
    /* BSRR (0x10): 位设置/清除 */
    /* BRR  (0x14): 位清除 */
    /* LCKR (0x18): 配置锁定 */
} GPIO_Registers_t;
```

**要求**:
- 使用 `volatile` 修饰每个字段
- 验证结构体大小为 7 × 4 = 28 字节
- 编写函数使用位域配置PC13为推挽输出

**提示**:
- 每个引脚在CRL/CRH中占4位: `MODE[1:0]` + `CNF[1:0]`
- IDR/ODR每个引脚占1位
- BSRR低16位是置位，高16位是清位

---

### 练习 7: 位带操作封装

实现一个通用的位带操作封装库：

```c
/**
 * 初始化位带操作环境
 * 计算并缓存常用寄存器的位带别名地址
 */

/**
 * 原子设置外设寄存器的指定位
 * @param reg_addr  寄存器地址
 * @param bit       比特编号
 */
void bb_periph_set(uint32_t reg_addr, uint32_t bit);

/**
 * 原子清除外设寄存器的指定位
 */
void bb_periph_clr(uint32_t reg_addr, uint32_t bit);

/**
 * 原子读取外设寄存器的指定位
 * @return 0或1
 */
uint32_t bb_periph_read(uint32_t reg_addr, uint32_t bit);
```

**要求**:
- 实现外设和SRAM两个版本
- 添加地址范围检查（调试模式下）
- 编写测试验证原子性（模拟中断场景）

**提示 — 地址范围检查**:
```c
// 外设位带区范围
// 带区: 0x40000000 ~ 0x400FFFFF
// 别名: 0x42000000 ~ 0x43FFFFFC

static inline int is_valid_periph_addr(uint32_t addr)
{
    return (addr >= 0x40000000U) && (addr <= 0x400FFFFFU);
}
```

---

### 练习 8: 位图（Bitmap）数据结构

实现一个简单的位图数据结构，用于管理资源分配：

```c
#define BITMAP_SIZE  32  /* 管理32个资源 */

typedef struct {
    uint32_t bits;  /* 位图存储 */
} Bitmap_t;

/**
 * 初始化位图（所有位清0）
 */
void bitmap_init(Bitmap_t *bm);

/**
 * 分配一个空闲位（找到第一个0位并置1）
 * @return  分配的位编号，-1表示无空闲位
 */
int bitmap_alloc(Bitmap_t *bm);

/**
 * 释放指定位（清0）
 * @param index  要释放的位编号
 */
void bitmap_free(Bitmap_t *bm, uint32_t index);

/**
 * 查询指定位是否已分配
 * @return 1=已分配，0=空闲
 */
int bitmap_is_used(Bitmap_t *bm, uint32_t index);

/**
 * 查询剩余空闲位数
 */
uint32_t bitmap_free_count(Bitmap_t *bm);
```

**测试场景**:
```c
Bitmap_t bm;
bitmap_init(&bm);

int a = bitmap_alloc(&bm);  // 分配位0
int b = bitmap_alloc(&bm);  // 分配位1
int c = bitmap_alloc(&bm);  // 分配位2

bitmap_free(&bm, b);        // 释放位1

int d = bitmap_alloc(&bm);  // 应该重新分配位1

// 验证: a=0, b=1, c=2, d=1
```

**提示**:
- 使用 `n & (-n)` 或 `n & (~n + 1)` 找到最低位的0（需要先取反）
- 使用 `__builtin_ctz()` (GCC内建函数) 可以直接计算尾部0的个数

---

## 参考答案

<details>
<summary>练习1 参考答案</summary>

```c
#define SET_BIT(REG, BIT)     ((REG) |=  (1U << (BIT)))
#define CLR_BIT(REG, BIT)     ((REG) &= ~(1U << (BIT)))
#define TOG_BIT(REG, BIT)     ((REG) ^=  (1U << (BIT)))
#define GET_BIT(REG, BIT)     (((REG) >> (BIT)) & 1U)
#define IS_SET(REG, BIT)      (((REG) & (1U << (BIT))) != 0U)
```

</details>

<details>
<summary>练习2 参考答案</summary>

```c
uint32_t read_field(uint32_t reg, uint32_t high, uint32_t low)
{
    uint32_t width = high - low + 1;
    uint32_t mask = (width >= 32U) ? 0xFFFFFFFFU : ((1U << width) - 1U);
    return (reg >> low) & mask;
}
```

</details>

<details>
<summary>练习3 参考答案</summary>

```c
/* 版本A: 逐位检查 */
uint32_t popcount_a(uint32_t n)
{
    uint32_t count = 0;
    for (int i = 0; i < 32; i++) {
        if (n & (1U << i)) {
            count++;
        }
    }
    return count;
}

/* 版本B: Brian Kernighan */
uint32_t popcount_b(uint32_t n)
{
    uint32_t count = 0;
    while (n) {
        n &= (n - 1U);
        count++;
    }
    return count;
}
```

</details>

<details>
<summary>练习4 参考答案</summary>

```c
uint32_t rotl32(uint32_t value, uint32_t count)
{
    count &= 31U;
    if (count == 0U) return value;
    return (value << count) | (value >> (32U - count));
}

uint32_t rotr32(uint32_t value, uint32_t count)
{
    count &= 31U;
    if (count == 0U) return value;
    return (value >> count) | (value << (32U - count));
}
```

</details>

<details>
<summary>练习5 参考答案</summary>

```c
uint32_t parity(uint32_t n)
{
    n ^= (n >> 16);
    n ^= (n >> 8);
    n ^= (n >> 4);
    n ^= (n >> 2);
    n ^= (n >> 1);
    return n & 1U;
}
```

</details>

<details>
<summary>练习6 参考答案</summary>

```c
typedef struct {
    volatile uint32_t CRL;    /* 0x00 */
    volatile uint32_t CRH;    /* 0x04 */
    volatile uint32_t IDR;    /* 0x08 */
    volatile uint32_t ODR;    /* 0x0C */
    volatile uint32_t BSRR;   /* 0x10 */
    volatile uint32_t BRR;    /* 0x14 */
    volatile uint32_t LCKR;   /* 0x18 */
} GPIO_Registers_t;

/* 或者使用位域 (注意: 布局是实现定义的) */
typedef struct {
    volatile uint32_t crl_pin0_mode : 2;
    volatile uint32_t crl_pin0_cnf  : 2;
    volatile uint32_t crl_pin1_mode : 2;
    volatile uint32_t crl_pin1_cnf  : 2;
    /* ... 继续定义其他引脚 ... */
} GPIO_Bitfield_t;
```

</details>

<details>
<summary>练习7 参考答案</summary>

```c
#include <stdint.h>

#define PERIPH_BASE    0x40000000U
#define PERIPH_BB_BASE 0x42000000U
#define SRAM_BASE      0x20000000U
#define SRAM_BB_BASE   0x22000000U

static inline volatile uint32_t *periph_bb_alias(uint32_t addr, uint32_t bit)
{
    return (volatile uint32_t *)(PERIPH_BB_BASE +
        (addr - PERIPH_BASE) * 32U + bit * 4U);
}

static inline volatile uint32_t *sram_bb_alias(uint32_t addr, uint32_t bit)
{
    return (volatile uint32_t *)(SRAM_BB_BASE +
        (addr - SRAM_BASE) * 32U + bit * 4U);
}

void bb_periph_set(uint32_t reg_addr, uint32_t bit)
{
    *periph_bb_alias(reg_addr, bit) = 1U;
}

void bb_periph_clr(uint32_t reg_addr, uint32_t bit)
{
    *periph_bb_alias(reg_addr, bit) = 0U;
}

uint32_t bb_periph_read(uint32_t reg_addr, uint32_t bit)
{
    return *periph_bb_alias(reg_addr, bit);
}
```

</details>

<details>
<summary>练习8 参考答案</summary>

```c
#include <stdint.h>

#define BITMAP_SIZE 32

typedef struct {
    uint32_t bits;
} Bitmap_t;

void bitmap_init(Bitmap_t *bm)
{
    bm->bits = 0;
}

int bitmap_alloc(Bitmap_t *bm)
{
    if (bm->bits == 0xFFFFFFFFU) {
        return -1;  /* 无空闲位 */
    }
    /* 找到第一个0位: 取反后找最低位的1 */
    uint32_t free_bits = ~bm->bits;
    uint32_t lowest = free_bits & (~free_bits + 1U);

    /* 计算位编号 */
    int index = 0;
    uint32_t tmp = lowest;
    while (tmp > 1U) {
        tmp >>= 1;
        index++;
    }

    /* 标记为已使用 */
    bm->bits |= lowest;

    return index;
}

void bitmap_free(Bitmap_t *bm, uint32_t index)
{
    if (index < BITMAP_SIZE) {
        bm->bits &= ~(1U << index);
    }
}

int bitmap_is_used(Bitmap_t *bm, uint32_t index)
{
    if (index >= BITMAP_SIZE) return 0;
    return (bm->bits >> index) & 1U;
}

uint32_t bitmap_free_count(Bitmap_t *bm)
{
    /* 统计0的个数 = 32 - 1的个数 */
    uint32_t n = ~bm->bits;
    uint32_t count = 0;
    while (n) {
        n &= (n - 1U);
        count++;
    }
    return count;
}
```

</details>
