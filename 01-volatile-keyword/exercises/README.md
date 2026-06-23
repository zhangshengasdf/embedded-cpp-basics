# 第01章练习题

> **目标**：巩固 `volatile` 知识，能在实际代码中正确识别和使用 `volatile`。

---

## 基础练习

### 练习 1：识别需要 volatile 的变量

**任务**：阅读以下代码，指出哪些变量需要加 `volatile`，哪些不需要，并解释原因。

```c
uint32_t counter = 0;           // ①
uint32_t delay_count = 0;       // ②
uint8_t uart_rx_buffer[256];    // ③
uint32_t *gpio_odr = (uint32_t *)0x4001100C;  // ④
uint32_t temp = 0;              // ⑤

void TIM2_IRQHandler(void) {
    counter++;                  // ⑥
}

void delay(uint32_t ms) {
    for (delay_count = 0; delay_count < ms; delay_count++) {  // ⑦
        for (uint32_t i = 0; i < 3600; i++);
    }
}

int main(void) {
    while (1) {
        temp = counter;         // ⑧
        *gpio_odr = temp;       // ⑨
    }
}
```

**提示**：
- 变量在 ISR 中修改，在 main 中读取 → 需要 volatile
- 变量只在普通函数中使用 → 不需要 volatile
- 指向硬件寄存器的指针 → 需要 volatile

<details>
<summary>参考答案</summary>

| 变量 | 需要 volatile？ | 原因 |
|------|----------------|------|
| ① counter | **需要** | 在 TIM2_IRQHandler（ISR）中修改，在 main 中读取 |
| ② delay_count | **不需要** | 只在 delay() 函数内部使用，编译器能正确追踪 |
| ③ uart_rx_buffer | **需要**（如果 DMA 写入） | DMA 控制器会直接修改这块内存，CPU 不知道 |
| ④ gpio_odr | **需要** | 指向硬件寄存器（GPIO 输出数据寄存器） |
| ⑤ temp | **不需要** | 只在 main 函数中赋值和使用 |
| ⑥ counter++ | 需要 volatile 声明，但本身不是原子操作 | volatile 保证读写到内存，但读-改-写仍可被中断 |
| ⑦ delay_count | **不需要** | 虽然在循环中，但只在 delay() 内部 |
| ⑧ temp = counter | counter 需要 volatile | 确保每次都从内存读取 counter 的最新值 |
| ⑨ *gpio_odr = temp | gpio_odr 需要 volatile | 确保写入真正到达硬件寄存器 |

</details>

---

### 练习 2：修复错误代码

**任务**：以下代码有 volatile 相关的 bug，请找出并修复。

```c
#include <stdint.h>

#define RCC_APB2ENR  (*(uint32_t *)0x40021018)
#define GPIOC_CRH    (*(uint32_t *)0x40011004)
#define GPIOC_ODR    (*(uint32_t *)0x4001100C)

uint8_t btn_pressed = 0;

void EXTI0_IRQHandler(void) {
    btn_pressed = 1;
}

void init_led(void) {
    RCC_APB2ENR |= (1 << 4);
    GPIOC_CRH &= ~(0xF << 20);
    GPIOC_CRH |= (0x3 << 20);
}

void main(void) {
    init_led();
    while (1) {
        if (btn_pressed) {
            GPIOC_ODR ^= (1 << 13);
            btn_pressed = 0;
        }
    }
}
```

**提示**：检查每个寄存器定义和共享变量。

<details>
<summary>参考答案</summary>

**问题 1**：寄存器定义缺少 `volatile`

```c
// 错误
#define RCC_APB2ENR  (*(uint32_t *)0x40021018)
#define GPIOC_CRH    (*(uint32_t *)0x40011004)
#define GPIOC_ODR    (*(uint32_t *)0x4001100C)

// 正确
#define RCC_APB2ENR  (*(volatile uint32_t *)0x40021018)
#define GPIOC_CRH    (*(volatile uint32_t *)0x40011004)
#define GPIOC_ODR    (*(volatile uint32_t *)0x4001100C)
```

**问题 2**：`btn_pressed` 缺少 `volatile`

```c
// 错误
uint8_t btn_pressed = 0;

// 正确
volatile uint8_t btn_pressed = 0;
```

**问题 3**（额外）：`GPIOC_ODR ^= (1 << 13)` 不是原子操作

在中断环境下，应该用 BSRR 寄存器：
```c
// 更好的写法
#define GPIOC_BSRR   (*(volatile uint32_t *)0x40011010)
GPIOC_BSRR = (1 << 13);           // 置位（亮）
// 或
GPIOC_BSRR = (1 << (13 + 16));    // 复位（灭）
```

</details>

---

### 练习 3：写一个安全的延时函数

**任务**：实现一个 `delay_ms()` 函数，使用 SysTick 中断和 `volatile` 变量。

**要求**：
- [ ] 使用 `volatile uint32_t sys_tick` 作为系统时钟计数
- [ ] SysTick 中断中递增 `sys_tick`
- [ ] `delay_ms()` 函数等待指定毫秒数
- [ ] 在 -O2 下正确工作

**参考代码框架**：

```c
#include <stdint.h>

/* TODO: 声明 sys_tick 为 volatile */
static uint32_t sys_tick = 0;

/* SysTick 中断处理函数 */
void SysTick_Handler(void) {
    /* TODO: 递增 sys_tick */
}

/* 获取当前 tick 值 */
uint32_t get_tick(void) {
    return sys_tick;
}

/* 延时指定毫秒数 */
void delay_ms(uint32_t ms) {
    uint32_t start = get_tick();
    /* TODO: 等待 ms 毫秒 */
}

int main(void) {
    /* 假设 SysTick 已配置为 1ms 中断 */
    while (1) {
        /* 切换 LED */
        delay_ms(500);
    }
}
```

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

static volatile uint32_t sys_tick = 0;  /* 关键：volatile */

void SysTick_Handler(void) {
    sys_tick++;
}

uint32_t get_tick(void) {
    return sys_tick;
}

void delay_ms(uint32_t ms) {
    uint32_t start = get_tick();
    while ((get_tick() - start) < ms) {
        /* 等待 */
    }
}

int main(void) {
    while (1) {
        /* 切换 LED */
        delay_ms(500);
    }
}
```

**关键点**：
1. `sys_tick` 必须是 `volatile`，否则编译器可能将其缓存
2. `get_tick()` 返回 `volatile` 变量的值，每次调用都会从内存读取
3. 无符号整数减法 `(get_tick() - start)` 在溢出时仍然正确（2^32 取模）

</details>

---

### 练习 4：分析汇编输出

**任务**：编译以下两段代码，对比汇编输出，解释差异。

```c
// 版本 A
uint32_t read_reg_A(void) {
    uint32_t *reg = (uint32_t *)0x40000000;
    uint32_t a = *reg;
    uint32_t b = *reg;
    uint32_t c = *reg;
    return a + b + c;
}

// 版本 B
uint32_t read_reg_B(void) {
    volatile uint32_t *reg = (volatile uint32_t *)0x40000000;
    uint32_t a = *reg;
    uint32_t b = *reg;
    uint32_t c = *reg;
    return a + b + c;
}
```

**编译命令**：
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S test.c -o test.s
```

**问题**：
1. 版本 A 的汇编中有几次 `ldr` 指令？为什么？
2. 版本 B 的汇编中有几次 `ldr` 指令？为什么？
3. 如果 `0x40000000` 是一个硬件计数器（每次读取自增），哪个版本的行为正确？

<details>
<summary>参考答案</summary>

**版本 A 的汇编**（-O2）：
```asm
read_reg_A:
    ldr     r3, =0x40000000
    ldr     r0, [r3]        @ 只读一次！
    lsls    r0, r0, #1      @ r0 = r0 * 2
    adds    r0, r0, r0      @ r0 = r0 * 2（即 a*4，但实际是 a+a+a=3a 的优化）
    bx      lr
```
只有 **1 次** `ldr`。编译器认为 `*reg` 不变，所以 `a == b == c`，直接算 `3*a`。

**版本 B 的汇编**（-O2）：
```asm
read_reg_B:
    ldr     r3, =0x40000000
    ldr     r0, [r3]        @ 读第一次
    ldr     r2, [r3]        @ 读第二次
    adds    r0, r0, r2      @ a + b
    ldr     r2, [r3]        @ 读第三次
    adds    r0, r0, r2      @ a + b + c
    bx      lr
```
有 **3 次** `ldr`。volatile 强制每次都从内存读取。

**如果 0x40000000 是自增计数器**：
- 版本 A：返回 `3 * 第一次读取的值`（错误）
- 版本 B：返回 `第一次 + 第二次 + 第三次`（正确，三个不同的值）

</details>

---

### 练习 5：volatile 指针练习

**任务**：解释以下声明的含义，哪些适合嵌入式使用？

```c
int *p1;
volatile int *p2;
int *volatile p3;
volatile int *volatile p4;
```

<details>
<summary>参考答案</summary>

| 声明 | p 本身 | *p 的类型 | 适合嵌入式？ |
|------|--------|-----------|-------------|
| `int *p1` | 普通 | 普通 int | 不适合寄存器 |
| `volatile int *p2` | 普通 | volatile int | **最适合寄存器** |
| `int *volatile p3` | volatile | 普通 int | 很少用 |
| `volatile int *volatile p4` | volatile | volatile int | 很少用 |

**最常用的是 `volatile int *p2`**，即"指向 volatile 数据的普通指针"。

理由：我们关心的是**指向的数据**是 volatile（硬件寄存器），而不是**指针本身**是 volatile。

示例：
```c
volatile uint32_t *tim2_cnt = (volatile uint32_t *)0x40000024;
uint32_t val = *tim2_cnt;  // 每次都从 0x40000024 读取
```

`p3` 的含义是"指针本身可能被外部修改"（比如指针存储在 ISR 可修改的位置），这在嵌入式中很少见。

</details>

---

## 进阶练习

### 练习 6：volatile 与编译器屏障

**任务**：研究 `asm volatile("" ::: "memory")` 的作用，解释它与 `volatile` 变量的区别。

**要求**：
- [ ] 写一个函数，使用编译器屏障防止跨屏障的内存访问被优化
- [ ] 对比使用 volatile 变量和使用编译器屏障的效果
- [ ] 说明各自的适用场景

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

/* 编译器屏障：阻止编译器跨越此屏障重排内存访问 */
#define barrier() __asm__ __volatile__("" ::: "memory")

uint32_t reg_a = 0;
uint32_t reg_b = 0;

/* 场景：必须先写 reg_a，再写 reg_b */
void write_order_with_barrier(void) {
    reg_a = 1;
    barrier();        /* 编译器不会把 reg_b = 2 移到 barrier 之前 */
    reg_b = 2;
}

/* 场景：用 volatile 也能达到类似效果 */
volatile uint32_t vol_a = 0;
uint32_t vol_b = 0;

void write_order_with_volatile(void) {
    vol_a = 1;        /* volatile 写，编译器不会重排 */
    vol_b = 2;
}
```

**区别**：
- `volatile`：作用于单个变量，确保该变量的每次访问都到达内存
- `barrier()`：作用于所有内存访问，确保屏障前的访问在屏障后的访问之前完成

**适用场景**：
- 硬件寄存器：用 `volatile`（针对特定地址）
- 内存顺序约束：用 `barrier()`（针对所有内存）
- 中断安全：通常两者结合使用

</details>

---

### 练习 7：volatile 的陷阱——自增操作

**任务**：分析以下代码在中断环境下的行为，解释为什么即使加了 `volatile` 仍然不安全。

```c
volatile uint32_t counter = 0;

void TIM2_IRQHandler(void) {
    counter++;  // 在 ISR 中
}

void main_loop(void) {
    while (1) {
        if (counter > 100) {
            counter = 0;  // 在主循环中
            do_something();
        }
    }
}
```

**问题**：
1. `counter++` 是几条指令？分别是什么？
2. 如果 ISR 在主循环的 `counter = 0` 执行到一半时触发，会发生什么？
3. 如何修复这个问题？

<details>
<summary>参考答案</summary>

**问题 1**：`counter++` 是 3 条指令

```asm
@ counter++ 编译为：
ldr   r0, [r3]     @ 1. 读取 counter 到寄存器
adds  r0, r0, #1   @ 2. 寄存器值加 1
str   r0, [r3]     @ 3. 写回内存
```

**问题 2**：竞态条件

假设主循环正在执行 `counter = 0`：

```
主循环执行:                ISR 触发:
str #0, [counter]         ← 此时 ISR 执行
                           ldr r0, [counter]  → r0 = 0
                           adds r0, #1        → r0 = 1
                           str r0, [counter]  → counter = 1
（主循环继续，但 counter 已经被 ISR 覆盖）
```

结果：`do_something()` 本应执行一次，但 counter 被 ISR 重置为 1，可能很长时间不会再次触发。

**问题 3**：修复方法

```c
/* 方法 1：关中断保护 */
void main_loop_fixed(void) {
    while (1) {
        __disable_irq();
        if (counter > 100) {
            counter = 0;
            __enable_irq();
            do_something();
        } else {
            __enable_irq();
        }
    }
}

/* 方法 2：用临时变量 + 原子读取 */
void main_loop_fixed2(void) {
    while (1) {
        uint32_t temp = counter;  /* 原子读取（单条 ldr） */
        if (temp > 100) {
            counter = 0;
            do_something();
        }
    }
}
```

**关键结论**：`volatile` 只保证"每次都读"，不保证"读-改-写是原子的"。需要原子操作时，必须使用关中断、硬件原子指令（LDREX/STREX）或 RTOS 互斥量。

</details>

---

### 练习 8：设计一个寄存器访问宏

**任务**：设计一组宏，用于安全地访问 STM32 外设寄存器，确保不会遗漏 `volatile`。

**要求**：
- [ ] 定义 `REG32(addr)` 宏，将地址转换为 `volatile uint32_t *` 并解引用
- [ ] 定义 `REG16(addr)` 和 `REG8(addr)` 类似宏
- [ ] 用这些宏定义 USART1 的寄存器
- [ ] 验证生成的汇编代码确实每次都读取寄存器

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

/* 寄存器访问宏——保证 volatile */
#define REG32(addr)  (*(volatile uint32_t *)(addr))
#define REG16(addr)  (*(volatile uint16_t *)(addr))
#define REG8(addr)   (*(volatile uint8_t *)(addr))

/* USART1 寄存器定义 */
#define USART1_BASE  0x40013800
#define USART1_SR    REG32(USART1_BASE + 0x00)   /* 状态寄存器 */
#define USART1_DR    REG32(USART1_BASE + 0x04)   /* 数据寄存器 */
#define USART1_BRR   REG32(USART1_BASE + 0x08)   /* 波特率寄存器 */
#define USART1_CR1   REG32(USART1_BASE + 0x0C)   /* 控制寄存器1 */
#define USART1_CR2   REG32(USART1_BASE + 0x10)   /* 控制寄存器2 */
#define USART1_CR3   REG32(USART1_BASE + 0x14)   /* 控制寄存器3 */

/* STM32 标准外设库的风格（更常用） */
typedef struct {
    volatile uint32_t SR;
    volatile uint32_t DR;
    volatile uint32_t BRR;
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t CR3;
} USART_TypeDef;

#define USART1 ((USART_TypeDef *)USART1_BASE)

/* 使用示例 */
void uart_send(uint8_t byte) {
    while (!(USART1_SR & (1u << 7))) {  /* 等待 TXE */
        /* REG32 保证每次读取 */
    }
    USART1_DR = byte;  /* REG32 保证写入 */
}

/* 结构体方式（标准库风格） */
void uart_send_struct(uint8_t byte) {
    while (!(USART1->SR & (1u << 7))) {
        /* 结构体成员声明为 volatile，保证每次读取 */
    }
    USART1->DR = byte;
}
```

**验证**：
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S uart.c -o uart.s
# 检查 while 循环中是否有 ldr 指令
```

</details>

---

## 思考题

1. **为什么 Linux 内核文档说 "volatile considered harmful"？**
   - 提示：在内核中，通常有更好的同步原语（锁、原子操作、内存屏障）

2. **C++ 的 `std::atomic` 和 `volatile` 有什么区别？**
   - 提示：`std::atomic` 保证原子性和内存顺序，`volatile` 只保证不优化

3. **如果一个变量既是 `volatile` 又是 `const`，是什么意思？**
   - 提示：想想只读的状态寄存器（如芯片 ID 寄存器）

---

**下一章**：[第02章 · const、static关键字](../02-const-static/) —— 理解 `const` 的正确用法、`static` 的作用域与生命周期。
