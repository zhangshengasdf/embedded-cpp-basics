# 第08章 · 原子操作与内存屏障(进阶)

> **目标**：理解原子操作与内存屏障的原理，掌握 C11 `<stdatomic.h>` 的用法，能在 ARM Cortex-M 上正确使用内存屏障指令和临界区保护机制。
>
> **前置知识**：[第07章 · 调试技术](../07-debugging/)（建议先完成第01章 volatile 和第04章内存模型）
>
> **本章时长**：约3小时（阅读 + 练习）

---

## TL;DR

> **30 秒速读**：原子操作保证"读-改-写"不被中断拆散，内存屏障保证指令执行顺序不被编译器或 CPU 打乱。在嵌入式中，中断随时可能插入两行代码之间，`counter++` 这样的操作在中断环境下**不是安全的**——它会被拆成三条指令（读、加、写）。C11 `<stdatomic.h>` 提供了标准化的原子操作，ARM 提供了 `DMB`/`DSB`/`ISB` 三条内存屏障指令，GCC 提供了 `__sync_synchronize()` 等内置函数。对于单核 MCU，最简单的临界区保护就是**关中断**。
>
> **如果只记一件事**：**在中断环境下，`volatile` 只保证"每次都读"，不保证"读-改-写是原子的"**——要实现原子操作，必须用硬件支持（LDREX/STREX、关中断）或 C11 原子类型。

---

## 1. 什么是原子操作？

### 原子性的定义

**原子（Atomic）** 来自希腊语 "atomos"，意为"不可分割"。在编程中，一个原子操作是指：

> **一个操作要么完全执行，要么完全不执行，不会出现"执行了一半"的状态。**

```c
// 非原子操作：counter++ 实际是三条指令
ldr   r0, [counter_addr]   // 1. 读取 counter 到寄存器
adds  r0, r0, #1           // 2. 寄存器值加 1
str   r0, [counter_addr]   // 3. 写回内存

// 如果中断恰好在步骤 1 和 3 之间触发，ISR 中也修改了 counter，
// 那么主程序写回时会覆盖 ISR 的修改 → 数据丢失！
```

### 为什么 volatile 不够？

| 保障 | volatile | 原子操作 |
|------|----------|----------|
| 每次都从内存读写 | **是** | **是** |
| 读-改-写不可拆分 | **否** | **是** |
| 内存顺序保证 | **否** | **可选**（memory order） |

`volatile` 解决的是**编译器优化**问题，原子操作解决的是**执行时序**问题。两者互补，不能互替。

---

## 2. C11 原子操作（`<stdatomic.h>`）

C11 标准引入了 `<stdatomic.h>` 头文件，提供了一套标准化的原子类型和操作。

### 2.1 原子类型

```c
#include <stdatomic.h>

atomic_int counter = 0;          // 原子整型
atomic_flag flag = ATOMIC_FLAG_INIT;  // 原子标志（最基础的原子类型）
atomic_int *shared_ptr = NULL;   // 原子指针（用于无锁数据结构）
```

**注意**：`atomic_int` 的大小与 `int` 相同（在 ARM 上通常是 32 位），但其读写保证原子性。

### 2.2 基本原子操作

```c
#include <stdatomic.h>

atomic_int counter = 0;

// 原子加载（读取）
int val = atomic_load(&counter);

// 原子存储（写入）
atomic_store(&counter, 42);

// 原子交换
int old = atomic_exchange(&counter, 100);

// 原子递增
int prev = atomic_fetch_add(&counter, 1);  // 返回加之前的值

// 原子递减
int prev2 = atomic_fetch_sub(&counter, 1);

// 原子比较并交换（CAS）
int expected = 42;
bool success = atomic_compare_exchange_strong(&counter, &expected, 100);
// 如果 counter == 42，则设为 100，返回 true
// 否则将 counter 的值写入 expected，返回 false
```

### 2.3 内存顺序（Memory Order）

C11 原子操作支持指定内存顺序，控制操作前后的内存可见性：

```c
#include <stdatomic.h>

atomic_int data = 0;
atomic_int ready = 0;

// 生产者
void producer(void) {
    atomic_store_explicit(&data, 42, memory_order_relaxed);
    atomic_store_explicit(&ready, 1, memory_order_release);
    // release: 保证 data 的写入在 ready 之前对其他线程可见
}

// 消费者
void consumer(void) {
    while (atomic_load_explicit(&ready, memory_order_acquire) == 0) {
        // acquire: 保证读到 ready=1 后，data 的值一定是 42
    }
    int val = atomic_load_explicit(&data, memory_order_relaxed);
    // val 一定是 42
}
```

**内存顺序选项**：

| 内存顺序 | 含义 | 嵌入式使用频率 |
|----------|------|---------------|
| `memory_order_relaxed` | 仅保证原子性，不保证顺序 | 最常用（单核 MCU） |
| `memory_order_acquire` | 读屏障：之后的读写不会重排到此操作之前 | 多核/RTOS |
| `memory_order_release` | 写屏障：之前的读写不会重排到此操作之后 | 多核/RTOS |
| `memory_order_acq_rel` | 同时具有 acquire 和 release | 读-改-写操作 |
| `memory_order_seq_cst` | 最强顺序（默认），全局一致 | 很少用（开销大） |

> **嵌入式建议**：在单核 Cortex-M 上，中断不会导致乱序，使用 `memory_order_relaxed` 即可保证原子性。多核系统或带 cache 的 MCU 需要更强的内存顺序。

### 2.4 atomic_flag——最基础的原子类型

`atomic_flag` 是唯一保证**无锁**的原子类型，可用于实现自旋锁：

```c
#include <stdatomic.h>

atomic_flag lock = ATOMIC_FLAG_INIT;

void acquire_lock(void) {
    // test_and_set: 原子地将 flag 设为 true，返回旧值
    while (atomic_flag_test_and_set(&lock)) {
        // 自旋等待
    }
}

void release_lock(void) {
    atomic_flag_clear(&lock);
}
```

---

## 3. 内存屏障

### 3.1 什么是内存屏障？

**内存屏障（Memory Barrier/Fence）** 是一条指令，用于：

1. **阻止编译器重排**：编译器不会将屏障前后的内存访问交换顺序
2. **阻止 CPU 重排**（在支持乱序执行的 CPU 上）：确保屏障前的内存操作在屏障后的操作之前完成

```
没有屏障:                    有屏障:
┌──────────────┐            ┌──────────────┐
│ 写入 A       │            │ 写入 A       │
│ 写入 B       │  ← 编译器  │ ─── 屏障 ─── │ ← 保证 A 在 B 之前写入
│ 读取 C       │    可能重排 │ 写入 B       │
│ 读取 D       │            │ 读取 C       │
└──────────────┘            │ ─── 屏障 ─── │ ← 保证 B、C 在 D 之前完成
                            │ 读取 D       │
                            └──────────────┘
```

### 3.2 为什么需要内存屏障？

**场景一：编译器重排**

```c
int data = 0;
volatile int flag = 0;

// 生产者
void produce(int value) {
    data = value;    // 写入数据
    flag = 1;        // 设置标志
}

// 编译器可能重排为:
void produce_optimized(int value) {
    flag = 1;        // 标志先设置了！
    data = value;    // 数据还没写入！
}
```

**场景二：中断安全**

```c
volatile uint32_t control_reg = 0;
volatile uint32_t data_reg = 0;

void send_command(uint32_t cmd) {
    data_reg = cmd;          // 先写数据
    control_reg = START_BIT; // 再启动传输
    // 如果编译器重排了顺序，外设可能读到错误的数据
}
```

### 3.3 ARM 内存屏障指令

ARM Cortex-M 提供三条内存屏障指令：

| 指令 | 全称 | 作用 | 何时使用 |
|------|------|------|----------|
| `DMB` | Data Memory Barrier | 确保屏障前的内存访问在屏障后的内存访问之前完成 | DMA 操作前后、外设配置后 |
| `DSB` | Data Synchronization Barrier | 确保屏障前的所有内存访问完成，且所有 cache/write buffer 操作完成 | 修改 MPU/Cache 后、中断使能前 |
| `ISB` | Instruction Synchronization Barrier | 清空流水线，确保后续指令从 cache/内存重新获取 | 修改代码后、切换上下文后 |

```c
// CMSIS 提供的封装函数（在 core_cm3.h 中）
#include "core_cm3.h"

void example(void) {
    *data_reg = 0x42;
    __DMB();           // 数据内存屏障：确保 data_reg 写入完成
    *control_reg = 1;  // 此时 data_reg 一定已经写入硬件
}
```

### 3.4 GCC 内存屏障内置函数

GCC 提供了平台无关的内存屏障函数：

```c
// 完整内存屏障（阻止编译器和 CPU 重排）
__sync_synchronize();

// 等价的 GCC 内联汇编写法
__asm__ __volatile__("dmb" ::: "memory");

// 仅编译器屏障（不生成硬件指令，只阻止编译器重排）
__asm__ __volatile__("" ::: "memory");

// CMSIS 封装（推荐）
__DMB();  // DMB ISH（内部共享域）
__DSB();  // DSB ISH
__ISB();  // ISB
```

### 3.5 屏障的层次

```
┌─────────────────────────────────────────────────────────┐
│                    内存屏障层次                           │
├─────────────────────────────────────────────────────────┤
│                                                         │
│  编译器屏障 (Compiler Barrier)                          │
│  ┌───────────────────────────────────────────────────┐ │
│  │ asm volatile("" ::: "memory")                     │ │
│  │ - 只阻止编译器重排                                  │ │
│  │ - 不生成任何硬件指令                                │ │
│  │ - 开销: 几乎为零                                   │ │
│  └───────────────────────────────────────────────────┘ │
│                      ↓                                  │
│  CPU 屏障 (Hardware Barrier)                           │
│  ┌───────────────────────────────────────────────────┐ │
│  │ DMB - 数据内存屏障                                  │ │
│  │ - 确保内存访问顺序                                  │ │
│  │ - 开销: 几个时钟周期                                │ │
│  ├───────────────────────────────────────────────────┤ │
│  │ DSB - 数据同步屏障                                  │ │
│  │ - 等待所有内存操作完成                               │ │
│  │ - 开销: 比 DMB 更高                                │ │
│  ├───────────────────────────────────────────────────┤ │
│  │ ISB - 指令同步屏障                                  │ │
│  │ - 清空流水线                                        │ │
│  │ - 开销: 最高                                        │ │
│  └───────────────────────────────────────────────────┘ │
│                                                         │
└─────────────────────────────────────────────────────────┘
```

---

## 4. 中断安全与临界区

### 4.1 中断中的竞态条件

在嵌入式系统中，中断随时可能打断主程序的执行：

```c
volatile uint32_t shared_counter = 0;

// 主循环
int main(void) {
    while (1) {
        shared_counter++;  // 读-加-写，三步操作
        // 如果中断在此时触发...
    }
}

// 中断服务程序
void TIM2_IRQHandler(void) {
    shared_counter++;  // 也被修改！
}
```

**问题**：`shared_counter++` 不是原子操作。如果主程序读取了旧值，中断修改了 `shared_counter`，主程序写回时会覆盖中断的修改。

### 4.2 禁止中断实现临界区

最简单、最直接的方法——**关中断**：

```c
#include <stdint.h>

// CMSIS 提供的关中断/开中断函数
// __disable_irq()  → 清除 PRIMASK，屏蔽所有可配置中断
// __enable_irq()   → 设置 PRIMASK，恢复中断

uint32_t atomic_add(volatile uint32_t *addr, uint32_t val) {
    uint32_t old;

    __disable_irq();      // 关中断
    old = *addr;
    *addr += val;
    __enable_irq();       // 开中断

    return old;
}
```

### 4.3 临界区保护宏

```c
#include <stdint.h>

/* 临界区进入/退出宏 */
#define CRITICAL_ENTER()  __disable_irq()
#define CRITICAL_EXIT()   __enable_irq()

/* 保存中断状态的版本（支持嵌套临界区） */
#define CRITICAL_ENTER_SAVED() \
    uint32_t _primask = __get_PRIMASK(); \
    __disable_irq()

#define CRITICAL_EXIT_SAVED() \
    __set_PRIMASK(_primask)

/* 使用示例 */
void safe_increment(volatile uint32_t *counter) {
    CRITICAL_ENTER_SAVED();
    (*counter)++;
    CRITICAL_EXIT_SAVED();
}
```

### 4.4 临界区的替代方案

| 方案 | 原子性 | 中断延迟 | 适用场景 |
|------|--------|----------|----------|
| 关中断 | 是 | 增加 | 单核 MCU，操作简单 |
| LDREX/STREX | 是 | 不增加 | 需要长时间操作 |
| C11 原子操作 | 是 | 不增加 | 编译器支持 C11 |
| Bit-banding | 是（单比特） | 不增加 | 单比特标志操作 |
| 互斥量 (RTOS) | 是 | 取决于实现 | 多任务系统 |

#### LDREX/STREX 指令

ARM Cortex-M 提供了独占访问指令，用于实现无锁原子操作：

```c
// 原子递增（不关中断，不阻塞其他中断）
uint32_t atomic_ldrex_strex_add(volatile uint32_t *addr, uint32_t val) {
    uint32_t old, new_val;
    do {
        old = __LDREXW(addr);        // 独占读取
        new_val = old + val;
    } while (__STREXW(new_val, addr) != 0);  // 独占写入，失败则重试
    __DMB();  // 内存屏障
    return old;
}
```

---

## 5. 代码示例

本章提供三个可运行的代码示例：

| 文件 | 内容 |
|------|------|
| [examples/atomic-demo.c](examples/atomic-demo.c) | C11 原子操作完整演示 |
| [examples/memory-barrier.c](examples/memory-barrier.c) | 内存屏障的必要性与用法 |
| [examples/interrupt-safety.c](examples/interrupt-safety.c) | 中断安全与临界区保护 |

### 编译命令

```bash
# 编译原子操作示例（需要 C11 和 GCC 内置原子支持）
arm-none-eabi-gcc -std=c11 -Wall -Wextra -mcpu=cortex-m3 -mthumb \
    -O2 -S examples/atomic-demo.c -o examples/atomic-demo.s

# 编译内存屏障示例
arm-none-eabi-gcc -std=c11 -Wall -Wextra -mcpu=cortex-m3 -mthumb \
    -O2 -S examples/memory-barrier.c -o examples/memory-barrier.s

# 编译中断安全示例
arm-none-eabi-gcc -std=c11 -Wall -Wextra -mcpu=cortex-m3 -mthumb \
    -O2 -S examples/interrupt-safety.c -o examples/interrupt-safety.s
```

> **注意**：`<stdatomic.h>` 需要 GCC 4.9+ 和 C11 标准。如果编译器不支持，可使用 GCC 内置函数（`__sync_*` 或 `__atomic_*`）作为替代。

---

## 6. STM32 实际应用

### 6.1 SysTick 计数器——安全的递增

```c
#include <stdint.h>
#include <stdatomic.h>

atomic_uint_fast32_t sys_tick = ATOMIC_VAR_INIT(0);

void SysTick_Handler(void) {
    atomic_fetch_add_explicit(&sys_tick, 1, memory_order_relaxed);
}

uint32_t get_tick(void) {
    return atomic_load_explicit(&sys_tick, memory_order_relaxed);
}

void delay_ms(uint32_t ms) {
    uint32_t start = get_tick();
    while ((get_tick() - start) < ms) {
        /* 等待 */
    }
}
```

### 6.2 DMA 传输完成标志

```c
#include <stdint.h>

volatile uint32_t dma_buffer[64];
volatile uint8_t dma_done = 0;

void DMA1_Channel1_IRQHandler(void) {
    DMA1->IFCR = DMA_IFCR_CTCIF1;  // 清除中断标志
    __DMB();  // 确保 DMA 写入的数据在设置标志之前对主程序可见
    dma_done = 1;
}

int main(void) {
    // 启动 DMA 传输...
    while (!dma_done) {
        /* 等待 DMA 完成 */
    }
    __DMB();  // 确保读取 dma_done 后再读取 dma_buffer
    // 此时 dma_buffer 中的数据一定是最新的
    process_data(dma_buffer, 64);
}
```

### 6.3 外设寄存器配置顺序

```c
#include <stdint.h>

#define RCC_APB2ENR  (*(volatile uint32_t *)0x40021018)
#define GPIOC_CRH    (*(volatile uint32_t *)0x40011004)

void init_gpio(void) {
    RCC_APB2ENR |= (1 << 4);    // 使能 GPIOC 时钟
    __DSB();                      // 等待时钟使能完成（关键！）
    GPIOC_CRH &= ~(0xF << 20);  // 配置 PC13
    GPIOC_CRH |= (0x3 << 20);
}
```

---

## 7. 本章代码结构

```
08-atomic-memory-barriers/
├── README.md              ← 你在这里
├── examples/
│   ├── atomic-demo.c      ← C11 原子操作演示
│   ├── memory-barrier.c   ← 内存屏障的必要性
│   └── interrupt-safety.c ← 中断安全与临界区
└── exercises/
    └── README.md          ← 练习题（5基础 + 3进阶）
```

---

## 8. 练习

详见 [exercises/README.md](exercises/README.md)。

---

## 9. 知识检查清单

学完本章，你应该能回答：

- [ ] 什么是原子操作？为什么 `counter++` 在中断环境下不安全？
- [ ] `volatile` 和原子操作的区别是什么？
- [ ] C11 `<stdatomic.h>` 提供了哪些原子类型和操作？
- [ ] `atomic_fetch_add` 和 `atomic_compare_exchange_strong` 分别做什么？
- [ ] 什么是内存屏障？编译器重排和 CPU 重排有什么区别？
- [ ] ARM 的三条内存屏障指令（DMB、DSB、ISB）分别在什么场景使用？
- [ ] `__sync_synchronize()` 和 `__DMB()` 的区别是什么？
- [ ] 如何用关中断实现临界区？为什么要保存中断状态？
- [ ] LDREX/STREX 指令如何实现无锁原子操作？
- [ ] 在 DMA 场景中，内存屏障的作用是什么？

---

## 10. 本教程完结

恭喜你完成了**嵌入式C/C++基础教程**的全部 8 个章节！

回顾一下你学到的内容：

| 章节 | 主题 | 核心收获 |
|------|------|----------|
| 01 | volatile | 编译器不会优化 volatile 变量的访问 |
| 02 | const/static | 作用域、生命周期、链接属性 |
| 03 | 位操作 | 寄存器操控的核心技能 |
| 04 | 内存模型 | Flash/SRAM 布局、栈与堆 |
| 05 | 链接脚本与启动 | 程序如何从上电到 main() |
| 06 | 编译器优化 | 理解优化行为，避免隐藏 bug |
| 07 | 调试技术 | 快速定位和修复 bug |
| 08 | 原子操作与内存屏障 | 中断安全、并发编程基础 |

现在你已经具备了进入 STM32 实战开发的基础。建议接下来学习 [STM32 嵌入式教程](../../embedded-stm32/)，将这些知识应用到实际硬件中。

---

## 参考资料

- [C11 标准 §7.17 Atomics](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf)
- [ARM Cortex-M3 Technical Reference Manual - Memory Barriers](https://developer.arm.com/documentation/ddi0337/latest)
- [ARM Cortex-M Programming Guide - Memory Model](https://developer.arm.com/documentation/dai0321/latest)
- [GCC Atomics Built-in Functions](https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html)
- [Linux Kernel Memory Barriers](https://www.kernel.org/doc/html/latest/core-api/wrappers/memory-barriers.html)

---

**本教程完结** -- 返回 [教程首页](../README.md) | 建议下一步: [STM32 嵌入式教程](../../embedded-stm32/)
