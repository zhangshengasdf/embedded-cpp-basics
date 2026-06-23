# 第08章练习题

> **目标**：巩固原子操作与内存屏障知识，能在中断环境下编写安全的代码。

---

## 基础练习

### 练习 1：识别非原子操作

**任务**：阅读以下代码，指出哪些操作在中断环境下是不安全的，并解释原因。

```c
#include <stdint.h>

volatile uint32_t counter = 0;
volatile uint16_t status = 0;
volatile uint32_t *gpio_odr = (volatile uint32_t *)0x4001100C;

void TIM2_IRQHandler(void) {
    counter++;                    // ①
    status |= (1 << 3);          // ②
    *gpio_odr &= ~(1 << 13);    // ③
}

int main(void) {
    while (1) {
        counter += 2;             // ④
        status = 0x00FF;          // ⑤
        *gpio_odr |= (1 << 13);  // ⑥
    }
}
```

**提示**：
- `counter++` 实际是读-加-写三步
- `|=` 和 `&=` 也是读-改-写
- 单条赋值语句对 32 位变量在 ARM 上是原子的

<details>
<summary>参考答案</summary>

| 操作 | 安全？ | 原因 |
|------|--------|------|
| ① `counter++` | **不安全** | 读-加-写三步，主循环可能在中间修改 counter |
| ② `status \|= (1 << 3)` | **不安全** | 读-改-写三步，主循环的 `status = 0x00FF` 可能在中间执行 |
| ③ `*gpio_odr &= ~(1 << 13)` | **不安全** | 读-改-写三步，与主循环的 `|=` 操作冲突 |
| ④ `counter += 2` | **不安全** | 同①，读-加-写三步 |
| ⑤ `status = 0x00FF` | **安全** | 单条 32 位写入在 ARM 上是原子的（16 位同理） |
| ⑥ `*gpio_odr \|= (1 << 13)` | **不安全** | 同③，读-改-写三步 |

**关键结论**：
- 单次读取（`x = status`）和单次写入（`status = 0x00FF`）在 ARM 上是原子的
- 读-改-写操作（`++`、`|=`、`&=`、`^=`）都不是原子的
- 应使用关中断、原子类型或硬件原子指令保护

</details>

---

### 练习 2：用关中断修复竞态条件

**任务**：以下代码在 ISR 和主循环之间存在竞态条件，请使用关中断修复。

```c
#include <stdint.h>

volatile uint32_t packet_count = 0;
volatile uint8_t rx_buffer[64];
volatile uint8_t rx_ready = 0;

void USART1_IRQHandler(void) {
    // 接收数据到 rx_buffer
    for (int i = 0; i < 64; i++) {
        rx_buffer[i] = (uint8_t)i;
    }
    packet_count++;    // 危险! 与主循环冲突
    rx_ready = 1;      // 设置标志
}

int main(void) {
    while (1) {
        if (rx_ready) {
            rx_ready = 0;
            // 处理数据...
            packet_count--;    // 危险! 与 ISR 冲突
        }
    }
}
```

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

volatile uint32_t packet_count = 0;
volatile uint8_t rx_buffer[64];
volatile uint8_t rx_ready = 0;

void USART1_IRQHandler(void) {
    for (int i = 0; i < 64; i++) {
        rx_buffer[i] = (uint8_t)i;
    }
    __disable_irq();
    packet_count++;    // 临界区: 保护读-改-写
    __enable_irq();
    rx_ready = 1;      // 单次写入，不需要保护
}

int main(void) {
    while (1) {
        if (rx_ready) {
            rx_ready = 0;
            __disable_irq();
            packet_count--;    // 临界区: 保护读-改-写
            __enable_irq();
        }
    }
}
```

**更简洁的写法**（使用原子操作）：

```c
#include <stdatomic.h>

atomic_uint_fast32_t packet_count = ATOMIC_VAR_INIT(0);
volatile uint8_t rx_buffer[64];
volatile uint8_t rx_ready = 0;

void USART1_IRQHandler(void) {
    for (int i = 0; i < 64; i++) {
        rx_buffer[i] = (uint8_t)i;
    }
    atomic_fetch_add(&packet_count, 1);
    rx_ready = 1;
}

int main(void) {
    while (1) {
        if (rx_ready) {
            rx_ready = 0;
            atomic_fetch_sub(&packet_count, 1);
        }
    }
}
```

</details>

---

### 练习 3：内存屏障位置判断

**任务**：在以下代码中标注需要内存屏障的位置，并解释原因。

```c
volatile uint32_t data[4] = {0};
volatile uint32_t data_ready = 0;

void DMA1_Channel1_IRQHandler(void) {
    // DMA 已经将数据写入 data[]
    DMA1->IFCR = DMA_IFCR_CTCIF1;  // 清除 DMA 中断标志
    data_ready = 1;                  // 设置数据就绪标志
}

int main(void) {
    while (1) {
        if (data_ready) {
            data_ready = 0;
            process(data[0], data[1], data[2], data[3]);
        }
    }
}
```

**问题**：
1. ISR 中清除标志和设置标志之间需要屏障吗？
2. 主循环中读取标志和读取数据之间需要屏障吗？
3. 如果需要，应该用哪种屏障？

<details>
<summary>参考答案</summary>

```c
volatile uint32_t data[4] = {0};
volatile uint32_t data_ready = 0;

void DMA1_Channel1_IRQHandler(void) {
    // DMA 已经将数据写入 data[]
    DMA1->IFCR = DMA_IFCR_CTCIF1;  // 清除 DMA 中断标志

    /* 需要屏障 1: 确保清除标志在设置标志之前完成 */
    __DMB();  // 或 compiler_barrier()

    data_ready = 1;  // 设置数据就绪标志
}

int main(void) {
    while (1) {
        if (data_ready) {
            data_ready = 0;

            /* 需要屏障 2: 确保读取标志后，再读取数据 */
            __DMB();  // 或 compiler_barrier()

            process(data[0], data[1], data[2], data[3]);
        }
    }
}
```

**分析**：

| 位置 | 需要屏障？ | 原因 |
|------|-----------|------|
| ISR: 清除标志 → 设置标志 | **是** | 确保清除标志的写入在设置标志之前对主程序可见 |
| 主循环: 读取标志 → 读取数据 | **是** | 确保不会在读取标志之前就预取了 data[] 的旧值 |

**选择屏障类型**：
- 单核 Cortex-M3: 编译器屏障（`asm volatile("" ::: "memory")`）通常足够
- 带 DMA 的系统: 需要 `__DMB()`（DMA 使用不同的总线主端）
- 带 cache 的系统: 可能需要 `__DSB()`

</details>

---

### 练习 4：比较并交换 (CAS) 实现

**任务**：使用 `__sync_bool_compare_and_swap` 实现一个安全的无锁递增函数。

```c
#include <stdint.h>

/* TODO: 实现原子递增，使用 CAS 循环 */
uint32_t atomic_increment(volatile uint32_t *addr) {
    /* 提示:
     * 1. 读取当前值
     * 2. 计算新值
     * 3. 用 CAS 尝试更新
     * 4. 如果失败，重试
     */
}
```

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

uint32_t atomic_increment(volatile uint32_t *addr) {
    uint32_t old_val, new_val;
    do {
        old_val = *addr;              // 读取当前值
        new_val = old_val + 1;        // 计算新值
    } while (!__sync_bool_compare_and_swap(addr, old_val, new_val));
    // CAS 失败说明其他上下文修改了 *addr，需要重试
    return new_val;
}

/* 或者更简单地使用内置函数 */
uint32_t atomic_increment_simple(volatile uint32_t *addr) {
    return __sync_add_and_fetch(addr, 1);  // 返回加之后的值
}
```

**CAS 循环的工作原理**：

```
1. old = *addr          // 读取当前值 (假设是 5)
2. new = old + 1        // 计算新值 (6)
3. CAS(addr, 5, 6)      // 尝试: 如果 *addr == 5, 设为 6
   ├── 成功: 返回 6
   └── 失败: *addr 已被修改 (可能是 7)
       ├── old = *addr   // 重新读取 (7)
       ├── new = old + 1 // 重新计算 (8)
       └── CAS(addr, 7, 8) // 再次尝试
```

</details>

---

### 练习 5：安全的标志操作

**任务**：使用原子操作实现一个线程安全的多标志变量（每个比特代表一个独立标志）。

```c
#include <stdint.h>

/*
 * 要求:
 * - 用一个 uint32_t 存储 32 个标志
 * - set_flag(n): 原子设置第 n 个标志
 * - clear_flag(n): 原子清除第 n 个标志
 * - test_flag(n): 原子测试第 n 个标志
 * - 所有操作在中断环境下安全
 */
```

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

/* 方法 1: 使用 __sync 内置函数 */
static volatile uint32_t flags = 0;

void set_flag(uint32_t n) {
    __sync_fetch_and_or(&flags, (1U << n));
}

void clear_flag(uint32_t n) {
    __sync_fetch_and_and(&flags, ~(1U << n));
}

int test_flag(uint32_t n) {
    return (__sync_fetch_and_add(&flags, 0) >> n) & 1U;
}

/* 方法 2: 使用关中断 */
static volatile uint32_t flags2 = 0;

void set_flag_irq(uint32_t n) {
    __disable_irq();
    flags2 |= (1U << n);
    __enable_irq();
}

void clear_flag_irq(uint32_t n) {
    __disable_irq();
    flags2 &= ~(1U << n);
    __enable_irq();
}

int test_flag_irq(uint32_t n) {
    /* 读取是原子的，不需要关中断 */
    return (flags2 >> n) & 1U;
}

/* 方法 3: 使用 BSRR (仅适用于 GPIO) */
/*
 * 在 STM32 上，GPIOC->BSRR 寄存器提供硬件原子位操作:
 *   GPIOC->BSRR = (1U << n);       // 原子置位
 *   GPIOC->BSRR = (1U << (n+16));  // 原子清位
 *   GPIOC->IDR & (1U << n)         // 读取
 */
```

</details>

---

## 进阶练习

### 练习 6：实现一个安全的环形缓冲区

**任务**：实现一个在 ISR（生产者）和主循环（消费者）之间安全共享的环形缓冲区。

**要求**：
- [ ] 缓冲区大小为 2 的幂（便于用位掩码取模）
- [ ] ISR 中写入数据（生产者）
- [ ] 主循环中读取数据（消费者）
- [ ] 使用内存屏障保证数据一致性
- [ ] 不使用关中断（允许中断随时触发）

```c
#include <stdint.h>

#define RING_SIZE 16  /* 必须是 2 的幂 */
#define RING_MASK (RING_SIZE - 1)

typedef struct {
    volatile uint32_t buffer[RING_SIZE];
    volatile uint32_t head;  /* 写入位置 (ISR 修改) */
    volatile uint32_t tail;  /* 读取位置 (主循环修改) */
} ring_buffer_t;

/* TODO: 实现以下函数 */
void ring_init(ring_buffer_t *rb);
int ring_put(ring_buffer_t *rb, uint32_t value);   /* ISR 中调用 */
int ring_get(ring_buffer_t *rb, uint32_t *value);   /* 主循环中调用 */
int ring_empty(ring_buffer_t *rb);
int ring_full(ring_buffer_t *rb);
```

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

#define RING_SIZE 16
#define RING_MASK (RING_SIZE - 1)

typedef struct {
    volatile uint32_t buffer[RING_SIZE];
    volatile uint32_t head;  /* 写入位置 (ISR 修改) */
    volatile uint32_t tail;  /* 读取位置 (主循环修改) */
} ring_buffer_t;

void ring_init(ring_buffer_t *rb) {
    rb->head = 0;
    rb->tail = 0;
}

int ring_full(ring_buffer_t *rb) {
    /* head + 1 == tail 表示满 */
    return ((rb->head + 1) & RING_MASK) == rb->tail;
}

int ring_empty(ring_buffer_t *rb) {
    return rb->head == rb->tail;
}

int ring_put(ring_buffer_t *rb, uint32_t value) {
    uint32_t next_head = (rb->head + 1) & RING_MASK;
    if (next_head == rb->tail) {
        return 0;  /* 缓冲区满 */
    }
    rb->buffer[rb->head] = value;
    __sync_synchronize();  /* 确保数据在更新 head 之前写入 */
    rb->head = next_head;
    return 1;  /* 成功 */
}

int ring_get(ring_buffer_t *rb, uint32_t *value) {
    if (rb->head == rb->tail) {
        return 0;  /* 缓冲区空 */
    }
    *value = rb->buffer[rb->tail];
    __sync_synchronize();  /* 确保读取数据在更新 tail 之前完成 */
    rb->tail = (rb->tail + 1) & RING_MASK;
    return 1;  /* 成功 */
}
```

**为什么需要内存屏障？**

```
生产者 (ISR):               消费者 (主循环):
buffer[head] = value;       value = buffer[tail];
__sync_synchronize();       __sync_synchronize();
head = next_head;           tail = next_tail;

没有屏障时，CPU/编译器可能:
1. 先更新 head，再写入 buffer (消费者看到新 head 但读到旧数据)
2. 先更新 tail，再读取 buffer (生产者看到旧 tail 但数据已被覆盖)
```

</details>

---

### 练习 7：临界区嵌套分析

**任务**：分析以下代码，找出嵌套临界区中的 bug 并修复。

```c
#include <stdint.h>

volatile uint32_t counter = 0;

void increment(void) {
    __disable_irq();
    counter++;
    __enable_irq();
}

void double_increment(void) {
    __disable_irq();
    increment();  // 调用了 increment，其中也会关中断再开中断
    increment();
    __enable_irq();
}

/* ISR 中也可能调用 increment */
void TIM2_IRQHandler(void) {
    increment();
}
```

**问题**：
1. `double_increment()` 中有什么问题？
2. 如果 ISR 在 `increment()` 的 `__enable_irq()` 之后、`double_increment()` 的 `__enable_irq()` 之前触发，会发生什么？
3. 如何修复？

<details>
<summary>参考答案</summary>

**问题 1**：嵌套临界区导致中断过早恢复

```c
void double_increment(void) {
    __disable_irq();       // 第一次关中断
    increment();           // → __disable_irq() (多余)
                          // → counter++
                          // → __enable_irq()  ← 问题! 此时中断被打开了!
    // 如果 ISR 此时触发，会打断 double_increment 的"临界区"
    increment();
    __enable_irq();        // 第二次开中断（可能已经是开的）
}
```

**问题 2**：竞态条件

```
double_increment 执行:              ISR 触发:
__disable_irq()                      (中断已屏蔽，等待)
increment():
  __disable_irq()                    (多余)
  counter++                          (counter = 1)
  __enable_irq()   ← 此时开中断!    TIM2_IRQHandler 触发
                                      increment():
                                        counter++  (counter = 2)
                                        __enable_irq()
(ISR 返回，继续执行)
increment():
  counter++                          (counter = 3)
__enable_irq()

结果: counter = 3，但 double_increment 本意是 +2
      如果 ISR 也在修改 counter，可能会丢失更新
```

**修复方案**：保存和恢复中断状态

```c
#include <stdint.h>

volatile uint32_t counter = 0;

void increment(void) {
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    counter++;
    __set_PRIMASK(primask);  /* 恢复之前的状态 */
}

void double_increment(void) {
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    counter++;
    counter++;
    __set_PRIMASK(primask);
}

/* 或者使用宏 */
#define CRITICAL_ENTER_SAVED() \
    do { uint32_t _primask = __get_PRIMASK(); __disable_irq();

#define CRITICAL_EXIT_SAVED() \
    __set_PRIMASK(_primask); } while(0)
```

</details>

---

### 练习 8：设计一个无锁单生产者-单消费者队列

**任务**：使用 C11 原子操作设计一个无锁队列，不使用关中断。

**要求**：
- [ ] 单生产者（ISR）单消费者（主循环）
- [ ] 使用 `atomic_int` 管理 head 和 tail
- [ ] 使用 `memory_order_release` 和 `memory_order_acquire` 保证数据一致性
- [ ] 支持多字节数据项

<details>
<summary>参考答案</summary>

```c
#include <stdatomic.h>
#include <stdint.h>
#include <stdbool.h>

#define QUEUE_SIZE 32  /* 必须是 2 的幂 */
#define QUEUE_MASK (QUEUE_SIZE - 1)

typedef struct {
    uint32_t data[QUEUE_SIZE];
    atomic_int head;  /* 生产者写入位置 */
    atomic_int tail;  /* 消费者读取位置 */
} spsc_queue_t;

void queue_init(spsc_queue_t *q) {
    atomic_store_explicit(&q->head, 0, memory_order_relaxed);
    atomic_store_explicit(&q->tail, 0, memory_order_relaxed);
}

bool queue_put(spsc_queue_t *q, uint32_t value) {
    int head = atomic_load_explicit(&q->head, memory_order_relaxed);
    int next_head = (head + 1) & QUEUE_MASK;
    int tail = atomic_load_explicit(&q->tail, memory_order_acquire);
    if (next_head == tail) {
        return false;  /* 队列满 */
    }
    q->data[head] = value;
    atomic_store_explicit(&q->head, next_head, memory_order_release);
    return true;
}

bool queue_get(spsc_queue_t *q, uint32_t *value) {
    int tail = atomic_load_explicit(&q->tail, memory_order_relaxed);
    int head = atomic_load_explicit(&q->head, memory_order_acquire);
    if (tail == head) {
        return false;  /* 队列空 */
    }
    *value = q->data[tail];
    atomic_store_explicit(&q->tail, (tail + 1) & QUEUE_MASK,
                          memory_order_release);
    return true;
}
```

**内存顺序解释**：

```
生产者 (ISR):                    消费者 (主循环):
q->data[head] = value;          head = load(&q->head, acquire);
store(&q->head, next, release); value = q->data[tail];
                                store(&q->tail, next, release);

release 保证: store 之前的所有写入 (data[head] = value)
              在其他线程看到 release 的 store 时一定可见。

acquire 保证: load 之后的所有读取 (q->data[tail])
              一定能看到 release 那边的写入。
```

</details>

---

## 思考题

1. **在 Cortex-M0 上，`atomic_int` 的读写是原子的吗？为什么？**
   - 提示：Cortex-M0 只支持 32 位对齐的原子读写

2. **为什么 `__sync_synchronize()` 比 `__DMB()` 更"重"？**
   - 提示：考虑它们的作用范围

3. **在带 cache 的 Cortex-M7 上，DMA 传输完成后需要什么屏障？**
   - 提示：考虑 cache 一致性

---

**返回**：[第08章 README](../README.md) | **返回首页**：[教程首页](../../embedded-cpp-basics/README.md)
