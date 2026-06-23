# 第06章练习题

> **目标**: 巩固编译器优化知识，能通过汇编对比验证优化效果，正确使用 `volatile` 防止优化导致的 bug。

---

## 基础练习

### 练习 1：优化级别对比

**任务**: 编译以下代码，分别用 `-O0`、`-O2`、`-Os` 三个级别，对比汇编输出的差异。

```c
#include <stdint.h>

uint32_t compute(uint32_t a, uint32_t b) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < a; i++) {
        sum += b * i;
    }
    return sum;
}
```

**编译命令**:
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -S exercise1.c -o exercise1_O0.s
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S exercise1.c -o exercise1_O2.s
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -Os -S exercise1.c -o exercise1_Os.s
```

**问题**:
1. 三个级别的汇编行数分别是多少？
2. `-O2` 相比 `-O0` 做了哪些优化？（提示：关注寄存器分配和循环结构）
3. `-O2` 和 `-Os` 的输出有区别吗？为什么？

<details>
<summary>参考答案</summary>

1. **汇编行数**:
   - `-O0`: 约 30-40 行（每次读写都到内存，完整的栈帧）
   - `-O2`: 约 10-15 行（寄存器分配，循环简化）
   - `-Os`: 约 10-15 行（与 -O2 类似，但可能减少展开）

2. **-O2 的优化**:
   - 变量 `sum` 和 `i` 分配到寄存器（不再读写内存）
   - 循环体简化为 `mla`（乘加）指令
   - 去掉了栈帧的建立和销毁

3. **-O2 vs -Os**:
   - 对于简单循环，两者输出通常相同
   - 对于复杂循环，`-Os` 会避免展开以节省空间
   - `-Os` 可能选择更小但稍慢的指令序列

</details>

---

### 练习 2：识别死代码

**任务**: 以下代码中哪些部分会被 `-O2` 优化掉？在汇编中验证。

```c
#include <stdint.h>

uint32_t exercise2(uint32_t x) {
    uint32_t a = x * 2;          // ①
    uint32_t b = x + 100;        // ②
    uint32_t c = a * b;          // ③

    if (x > 1000) {              // ④
        return c * 2;
    }

    uint32_t d = 0;
    for (uint32_t i = 0; i < 100000; i++) {
        d++;                     // ⑤
    }

    return c + d;
}
```

**提示**: 分别用 `-O0` 和 `-O2` 编译，对比汇编中指令数量。

<details>
<summary>参考答案</summary>

**-O2 下的优化**:

1. **① a = x * 2**: 保留（`lsls r0, r0, #1`）
2. **② b = x + 100**: 保留（`adds r3, r0, #100`）
3. **③ c = a * b**: 保留（`mul r2, r3, r0`）
4. **④ if (x > 1000)**: 保留（条件判断）
5. **⑤ d++ 循环**: **被删除！** 空循环被完全优化掉

**关键观察**:
- 空循环 `for (i=0; i<100000; i++) { d++; }` 被删除
- 编译器证明 `d` 在循环后的值是 100000（常量传播）
- 但如果 `d` 只用于 `return c + d`，且 `d` 是常量，编译器直接算出 `c + 100000`

**验证方法**:
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S exercise2.c -o exercise2.s
# 搜索 "100000" 或 "0x186A0" — 如果存在说明编译器做了常量传播
```

</details>

---

### 练习 3：循环展开分析

**任务**: 编译以下两个函数，对比 `-O2` 和 `-Os` 下的汇编差异。

```c
#include <stdint.h>

void copy_array(uint32_t *dst, const uint32_t *src, uint32_t len) {
    for (uint32_t i = 0; i < len; i++) {
        dst[i] = src[i];
    }
}

void copy_4(uint32_t *dst, const uint32_t *src) {
    for (uint32_t i = 0; i < 4; i++) {
        dst[i] = src[i];
    }
}
```

**问题**:
1. `copy_array`（长度未知）在 `-O2` 下会展开吗？
2. `copy_4`（长度已知为 4）在 `-O2` 下会展开吗？
3. `-Os` 对两者的处理有什么不同？

<details>
<summary>参考答案</summary>

1. **copy_array（长度未知）**:
   - `-O2`: 不会展开（长度是运行时变量），但会优化循环体
   - `-Os`: 同样不展开

2. **copy_4（长度已知为 4）**:
   - `-O2`: **会展开**为 4 次 `ldr` + 4 次 `str`
   - `-Os`: **可能不展开**（节省代码空间）

3. **关键区别**:
   - 编译器只在循环次数**编译时已知**时才展开
   - `-Os` 会更保守地展开，优先考虑代码大小
   - 展开后的代码使用更多指令但更少的分支跳转

</details>

---

### 练习 4：volatile 阻止优化验证

**任务**: 编译以下代码，用 `-O2` 分别生成有 `volatile` 和无 `volatile` 的汇编，对比差异。

```c
#include <stdint.h>

/* 版本 A: 无 volatile */
uint32_t read_three_A(void) {
    uint32_t *reg = (uint32_t *)0x40000024;
    uint32_t a = *reg;
    uint32_t b = *reg;
    uint32_t c = *reg;
    return a + b + c;
}

/* 版本 B: 有 volatile */
uint32_t read_three_B(void) {
    volatile uint32_t *reg = (volatile uint32_t *)0x40000024;
    uint32_t a = *reg;
    uint32_t b = *reg;
    uint32_t c = *reg;
    return a + b + c;
}
```

**问题**:
1. 版本 A 中有几次 `ldr` 指令？为什么？
2. 版本 B 中有几次 `ldr` 指令？为什么？
3. 如果 `0x40000024` 是 TIM2->CNT（每次读取值不同），哪个版本正确？

<details>
<summary>参考答案</summary>

**版本 A 的汇编**（-O2）:
```asm
read_three_A:
    ldr     r3, =0x40000024
    ldr     r0, [r3]           @ 只读一次！
    mov     r2, #3
    mul     r0, r0, r2         @ r0 = r0 * 3
    bx      lr
```
只有 **1 次** `ldr`。编译器认为 `*reg` 不变，直接算 `3 * 第一次读取的值`。

**版本 B 的汇编**（-O2）:
```asm
read_three_B:
    ldr     r3, =0x40000024
    ldr     r0, [r3]           @ 第一次读
    ldr     r2, [r3]           @ 第二次读
    adds    r0, r0, r2
    ldr     r2, [r3]           @ 第三次读
    adds    r0, r0, r2
    bx      lr
```
有 **3 次** `ldr`。volatile 强制每次都从内存读取。

**如果 0x40000024 是 TIM2->CNT**:
- 版本 A: 返回 `3 * 第一次读取的值`（错误）
- 版本 B: 返回 `第一次 + 第二次 + 第三次`（正确）

</details>

---

### 练习 5：内联函数 vs 宏

**任务**: 编译以下代码，对比汇编输出，回答问题。

```c
#include <stdint.h>

#define ABS_MACRO(x)   ((x) < 0 ? -(x) : (x))

static inline int32_t abs_inline(int32_t x) {
    return (x < 0) ? -x : x;
}

int32_t test_macro(int32_t a, int32_t b) {
    return ABS_MACRO(a - b) + ABS_MACRO(a + b);
}

int32_t test_inline(int32_t a, int32_t b) {
    return abs_inline(a - b) + abs_inline(a + b);
}
```

**问题**:
1. 两者的汇编输出是否相同？
2. 如果将参数改为 `a++` 和 `b--`，哪个版本会有问题？
3. 在嵌入式中，什么场景下应该用 inline 而不是宏？

<details>
<summary>参考答案</summary>

1. **汇编输出**: 在 `-O2` 下通常**完全相同**，因为 `static inline` 函数会被内联展开。

2. **副作用问题**:
   ```c
   test_macro(a++, b--);   /* 宏展开: ((a++ - b--) < 0 ? -(a++ - b--) : (a++ - b--)) */
                            /* a 和 b 被自增/自减多次！未定义行为 */
   test_inline(a++, b--);  /* inline: 参数只在调用时求值一次 */
                            /* 正确: 先求 a++ 和 b--，再传入函数 */
   ```

3. **推荐使用 inline 的场景**:
   - 参数可能有副作用（如 `i++`）
   - 需要类型检查
   - 需要在调试器中单步执行
   - 逻辑较复杂（多行代码）

   **推荐使用宏的场景**:
   - 寄存器地址定义（`#define REG (*(volatile uint32_t *)addr)`）
   - 需要泛型（C99 不支持泛型 inline）
   - 编译时常量（`#define BUFFER_SIZE 256`）

</details>

---

## 进阶练习

### 练习 6：volatile 性能影响测量

**任务**: 编译以下代码，对比有无 `volatile` 的汇编指令数，估算性能差异。

```c
#include <stdint.h>

/* 版本 A: 无 volatile */
uint32_t sum_array_normal(const uint32_t *data, uint32_t len) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < len; i++) {
        sum += data[i];
    }
    return sum;
}

/* 版本 B: 有 volatile（模拟错误使用） */
uint32_t sum_array_volatile(const uint32_t *data, uint32_t len) {
    volatile uint32_t sum = 0;
    for (uint32_t i = 0; i < len; i++) {
        sum += data[i];
    }
    return sum;
}
```

**问题**:
1. 版本 A 的循环体有几条指令？
2. 版本 B 的循环体有几条指令？
3. 如果 `len = 1000`，估算两者的执行时间差异（假设每次 `ldr`/`str` 需要 2 个时钟周期）。

<details>
<summary>参考答案</summary>

**版本 A 的循环体**（-O2）:
```asm
@ sum 在寄存器 r2 中
    ldr     r4, [r0, r3, lsl #2]   @ 读取 data[i]
    add     r2, r2, r4              @ sum += data[i]
    add     r3, r3, #1              @ i++
    cmp     r3, r1                  @ i < len?
    bne     .L3
```
每次循环: **5 条指令**，1 次内存读取（data[i]）

**版本 B 的循环体**（-O2）:
```asm
@ sum 在内存中
    ldr     r2, [sp, #4]           @ 读取 sum（每次）
    ldr     r4, [r0, r3, lsl #2]   @ 读取 data[i]
    add     r2, r2, r4              @ sum += data[i]
    str     r2, [sp, #4]           @ 写回 sum（每次）
    add     r3, r3, #1              @ i++
    cmp     r3, r1                  @ i < len?
    bne     .L3
```
每次循环: **7 条指令**，3 次内存访问

**性能估算**（len = 1000，72MHz Cortex-M3）:
- 版本 A: 1000 × 5 = 5000 条指令 ≈ 70μs
- 版本 B: 1000 × 7 = 7000 条指令 ≈ 97μs
- 差异: 约 **40% 的性能损失**

**关键教训**: 不要滥用 `volatile`！只在确实需要的地方使用。

</details>

---

### 练习 7：inline 策略分析

**任务**: 以下代码中，哪些函数会被内联？哪些不会？为什么？

```c
#include <stdint_t.h>

/* 函数 A: 3 行，只调用一次 */
static uint32_t func_a(uint32_t x) {
    return x * x + 1;
}

/* 函数 B: 3 行，调用 10 次 */
static uint32_t func_b(uint32_t x) {
    return x + 1;
}

/* 函数 C: 50 行，调用 1 次 */
static uint32_t func_c(uint32_t x) {
    uint32_t result = 0;
    for (uint32_t i = 0; i < x; i++) {
        result += i * i;
        result ^= (result << 3);
        result += i;
    }
    return result;
}

/* 函数 D: 2 行，使用 inline 关键字 */
static inline uint32_t func_d(uint32_t x) {
    return x * 2;
}

uint32_t test(void) {
    uint32_t r = 0;
    r += func_a(10);      // 调用 1
    for (uint32_t i = 0; i < 10; i++) {
        r += func_b(i);   // 调用 10
    }
    r += func_c(5);       // 调用 1
    r += func_d(3);       // 调用 1
    return r;
}
```

**问题**:
1. 在 `-O2` 下，哪些函数会被内联？哪些会被保留为独立函数？
2. `inline` 关键字对编译器的决策有多大影响？
3. 如果把 `func_b` 的调用次数改为 100 次，内联决策会改变吗？

<details>
<summary>参考答案</summary>

**-O2 下的内联决策**:

| 函数 | 代码行数 | 调用次数 | 是否内联 | 原因 |
|------|----------|----------|----------|------|
| `func_a` | 3 | 1 | **是** | 短小，调用少 |
| `func_b` | 3 | 10 | **是** | 很短，调用 10 次仍在阈值内 |
| `func_c` | 50 | 1 | **否** | 太长，内联会显著增大代码 |
| `func_d` | 2 | 1 | **是** | 非常短，且有 `inline` 提示 |

**关键观察**:
1. GCC 的 `-O2` 内联阈值大约是 **代码行数 × 调用次数 < 某个阈值**
2. `inline` 关键字只是**建议**，编译器可能忽略（尤其是大函数）
3. `static inline` 组合更有效（`static` 允许编译器看到所有调用点）
4. 如果 `func_b` 调用 100 次，编译器可能选择不内联（代码膨胀太大）

**验证方法**:
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S exercise7.c -o exercise7.s
# 搜索 func_a, func_b, func_c, func_d
# 被内联的函数不会出现为独立标签
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -Winline -S exercise7.c 2>&1
# -Winline 会报告为什么某些函数没有被内联
```

</details>

---

### 练习 8：综合分析——STM32 GPIO 驱动优化

**任务**: 分析以下 STM32 GPIO 驱动代码在不同优化级别下的行为，找出所有潜在的优化相关 bug。

```c
#include <stdint.h>

/* 寄存器定义（缺少 volatile） */
#define RCC_APB2ENR   (*(uint32_t *)0x40021018)
#define GPIOC_CRH     (*(uint32_t *)0x40011004)
#define GPIOC_ODR     (*(uint32_t *)0x4001100C)
#define GPIOC_IDR     (*(uint32_t *)0x40011008)

/* 中断标志 */
uint8_t button_pressed = 0;

void EXTI0_IRQHandler(void) {
    button_pressed = 1;
}

/* 延时函数 */
void delay(uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        /* 空循环 */
    }
}

/* 初始化 */
void init(void) {
    RCC_APB2ENR |= (1 << 4);      /* 使能 GPIOC 时钟 */
    GPIOC_CRH &= ~(0xF << 20);    /* 清除 PC13 配置 */
    GPIOC_CRH |= (0x3 << 20);     /* PC13 输出模式 50MHz */
}

/* 主循环 */
int main(void) {
    init();
    while (1) {
        if (button_pressed) {
            GPIOC_ODR ^= (1 << 13);   /* 翻转 LED */
            button_pressed = 0;
            delay(100000);
        }
    }
}
```

**任务**:
1. 找出所有缺少 `volatile` 的地方
2. 找出所有会被 `-O2` 优化掉的代码
3. 修复所有问题，给出正确的代码

<details>
<summary>参考答案</summary>

**问题 1: 寄存器定义缺少 volatile**

```c
/* 错误 */
#define RCC_APB2ENR   (*(uint32_t *)0x40021018)
#define GPIOC_CRH     (*(uint32_t *)0x40011004)
#define GPIOC_ODR     (*(uint32_t *)0x4001100C)
#define GPIOC_IDR     (*(uint32_t *)0x40011008)

/* 正确 */
#define RCC_APB2ENR   (*(volatile uint32_t *)0x40021018)
#define GPIOC_CRH     (*(volatile uint32_t *)0x40011004)
#define GPIOC_ODR     (*(volatile uint32_t *)0x4001100C)
#define GPIOC_IDR     (*(volatile uint32_t *)0x40011008)
```

**问题 2: 中断标志缺少 volatile**

```c
/* 错误 */
uint8_t button_pressed = 0;

/* 正确 */
volatile uint8_t button_pressed = 0;
```

**问题 3: 延时循环被优化掉**

```c
/* 错误 */
void delay(uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        /* 空循环 — -O2 下被删除 */
    }
}

/* 正确方案 1: 使用 volatile */
void delay(uint32_t count) {
    volatile uint32_t i;
    for (i = 0; i < count; i++) {
        /* volatile 阻止删除 */
    }
}

/* 正确方案 2（更好）: 使用 SysTick */
volatile uint32_t sys_tick = 0;
void SysTick_Handler(void) { sys_tick++; }
void delay_ms(uint32_t ms) {
    uint32_t start = sys_tick;
    while ((sys_tick - start) < ms) {}
}
```

**问题 4: GPIOC_ODR 的读-改-写不是原子操作**

```c
/* 错误 */
GPIOC_ODR ^= (1 << 13);  /* 读-改-写，可能被中断打断 */

/* 正确: 使用 BSRR 寄存器（原子操作） */
#define GPIOC_BSRR   (*(volatile uint32_t *)0x40011010)
#define GPIOC_BRR    (*(volatile uint32_t *)0x40011014)

/* 翻转需要先读 ODR，再用 BSRR/BRR 设置 */
uint32_t odr = GPIOC_ODR;
if (odr & (1 << 13)) {
    GPIOC_BRR = (1 << 13);    /* 原子复位 */
} else {
    GPIOC_BSRR = (1 << 13);   /* 原子置位 */
}
```

**修复后的完整代码**:
```c
#include <stdint.h>

#define RCC_APB2ENR   (*(volatile uint32_t *)0x40021018)
#define GPIOC_CRH     (*(volatile uint32_t *)0x40011004)
#define GPIOC_ODR     (*(volatile uint32_t *)0x4001100C)
#define GPIOC_IDR     (*(volatile uint32_t *)0x40011008)
#define GPIOC_BSRR    (*(volatile uint32_t *)0x40011010)
#define GPIOC_BRR     (*(volatile uint32_t *)0x40011014)

volatile uint8_t button_pressed = 0;

void EXTI0_IRQHandler(void) {
    button_pressed = 1;
}

void delay_ms(uint32_t ms) {
    volatile uint32_t i;
    for (i = 0; i < ms * 8000; i++) {}  /* 粗略延时 */
}

void init(void) {
    RCC_APB2ENR |= (1 << 4);
    GPIOC_CRH &= ~(0xF << 20);
    GPIOC_CRH |= (0x3 << 20);
}

int main(void) {
    init();
    while (1) {
        if (button_pressed) {
            button_pressed = 0;
            /* 翻转 LED */
            uint32_t odr = GPIOC_ODR;
            if (odr & (1 << 13)) {
                GPIOC_BRR = (1 << 13);
            } else {
                GPIOC_BSRR = (1 << 13);
            }
            delay_ms(500);
        }
    }
}
```

</details>

---

## 自检标准

完成练习后，检查以下要点：

- [ ] 能够区分 `-O0`、`-O2`、`-Os` 的汇编输出差异
- [ ] 能够识别哪些代码会被死代码消除优化掉
- [ ] 理解循环展开的条件和影响
- [ ] 能够通过汇编对比验证 `volatile` 的效果
- [ ] 理解 `inline` 函数与宏的优缺点
- [ ] 能够找出嵌入式代码中所有缺少 `volatile` 的地方
- [ ] 理解不必要的 `volatile` 会带来性能损失
- [ ] 能够使用 `-S` 选项查看编译器的优化结果
- [ ] 理解空循环为什么会被删除以及如何正确实现延时
- [ ] 能够在实际项目中选择合适的优化级别

---

**下一章**: [第07章 · 调试技术](../../07-debugging/) — 掌握 assert、GDB 调试、常见 bug 排查方法。
