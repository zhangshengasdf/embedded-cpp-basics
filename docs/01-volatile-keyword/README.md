# 第01章 · volatile关键字深度剖析

> **目标**：理解 `volatile` 的本质，掌握它在嵌入式开发中的正确用法，能通过汇编对比看懂编译器优化行为。
> 学完本章，你将彻底明白"为什么寄存器操作必须加 volatile"。

## TL;DR

> **30 秒速读**：`volatile` 告诉编译器"这个变量可能被外部因素改变，不要优化对它的读写"。没有 `volatile`，编译器在 `-O2` 下会把循环中的寄存器读取优化成只读一次，导致死循环。嵌入式中三类场景必须用 `volatile`：硬件寄存器、中断标志、多核/多线程共享变量。但 `volatile` **不保证原子性**，也**不保证内存顺序**——它只管"每次都读"，不管"读的时候别人有没有在写"。
>
> **如果只记一件事**：**访问硬件寄存器时，指针必须是 `volatile` 的**——否则 `-O2` 优化会让你的程序行为完全错误，而且在 `-O0` 下测试正常，上线就出 bug。

---

## 1. volatile 是什么？

### 定义

`volatile` 是 C/C++ 语言的关键字，用于告诉编译器：

> "这个变量的值可能在程序的**可见控制流之外**被修改，你不能对它做任何优化假设。"

```c
volatile uint32_t *reg = (volatile uint32_t *)0x40000000;
```

编译器看到 `volatile` 后会：
- **每次都从内存地址重新读取**（不缓存到寄存器）
- **每次都真正写入内存**（不延迟、不省略）
- **不重排 volatile 变量之间的操作**（C11 起有更明确的语义）

### volatile 解决什么问题？

编译器优化的目标是"减少不必要的内存访问"。对于普通变量：

```c
uint32_t x = *reg;  // 第一次读
uint32_t y = *reg;  // 编译器认为：x 刚读过，值没变，直接用 x 的值
```

但如果 `reg` 指向的是硬件寄存器（比如定时器计数值），它的值**随时可能被硬件改变**。编译器不知道这一点，就会把第二次读取优化掉。

---

## 2. 为什么嵌入式必须用 volatile？

### 场景一：硬件寄存器

硬件寄存器的值由外设硬件实时更新，CPU 的代码逻辑无法控制它何时变化。

```c
// 错误：没有 volatile
uint32_t *timer_cnt = (uint32_t *)0x40000000;
while (*timer_cnt < 1000) {
    // 编译器可能只读一次，然后死循环
}

// 正确：加 volatile
volatile uint32_t *timer_cnt = (volatile uint32_t *)0x40000000;
while (*timer_cnt < 1000) {
    // 每次循环都重新读取寄存器
}
```

**典型寄存器地址**（STM32F103）：

| 外设 | 基地址 | 说明 |
|------|--------|------|
| TIM2->CNT | 0x40000024 | 定时器2计数器 |
| GPIOC->IDR | 0x40011008 | GPIOC输入数据 |
| USART1->SR | 0x40013800 | 串口1状态寄存器 |
| ADC1->DR | 0x4001244C | ADC1数据寄存器 |

### 场景二：中断标志

中断服务程序（ISR）修改的变量，主循环需要读取：

```c
// 错误：flag 没有 volatile
uint8_t flag = 0;

void USART1_IRQHandler(void) {
    flag = 1;  // 中断中设置
}

int main(void) {
    while (1) {
        if (flag) {       // 编译器可能永远读到 0
            handle_data();
            flag = 0;
        }
    }
}
```

编译器的推理：`flag` 在 `main` 函数的循环中没有被修改（ISR 的修改编译器看不到），所以可以把 `flag` 缓存到寄存器，永远读到初始值 0。

### 场景三：多线程/多核共享变量

FreeRTOS 中两个任务共享的变量：

```c
// 错误：shared_data 没有 volatile
uint32_t shared_data = 0;

void task_producer(void *param) {
    shared_data = 42;
    // ...
}

void task_consumer(void *param) {
    while (shared_data == 0) {
        // 可能永远等不到
    }
}
```

> **重要提醒**：`volatile` **不等于线程安全**！它只保证"每次都读"，不保证"读到的值是最新的"（需要内存屏障），也不保证"读写是原子的"（需要锁或原子操作）。详见第08章。

---

## 3. 编译器如何优化——汇编级对比

### 实验代码

```c
// 实验：等待寄存器值变为非零
void wait_for_ready(void) {
    uint32_t *reg = (uint32_t *)0x40000000;
    while (*reg == 0) {
        // 等待
    }
}
```

### -O0 编译（无优化）

```asm
wait_for_ready:
    ldr r3, =0x40000000    @ 加载地址
.L3:
    ldr r2, [r3]           @ 每次都从内存读
    cmp r2, #0             @ 比较
    beq .L3                @ 为零则继续循环
    bx lr                  @ 返回
```

**结论**：`-O0` 下没问题，每次都读内存。

### -O2 编译（无 volatile）

```asm
wait_for_ready:
    ldr r3, =0x40000000
    ldr r2, [r3]           @ 只读一次！
    cmp r2, #0
    beq .L3                @ 永远跳转——r2 不会变
    bx lr
.L3:
    b .L3                  @ 死循环！直接跳自己
```

**结论**：编译器把 `ldr r2, [r3]` 移到了循环外，`r2` 永远是第一次读到的值。如果寄存器初始为 0，程序永远卡死。

### -O2 编译（有 volatile）

```asm
wait_for_ready:
    ldr r3, =0x40000000
.L3:
    ldr r2, [r3]           @ 每次循环都重新读取
    cmp r2, #0
    beq .L3                @ 为零则继续
    bx lr
```

**结论**：`volatile` 强制编译器在循环体内每次都生成 `ldr` 指令，正确读取硬件状态。

### 三种情况对比表

| 编译选项 | volatile | 循环内读取次数 | 行为正确？ |
|----------|----------|----------------|------------|
| `-O0` | 无 | 每次都读 | 正确（但性能差） |
| `-O2` | 无 | 只读一次 | **错误**（死循环） |
| `-O2` | 有 | 每次都读 | 正确（最佳实践） |

> **关键结论**：不要依赖 `-O0` 来"保证正确"——开发时用 `-O0` 测试正常，切到 `-O2` 发布就出 bug，这是嵌入式最常见的坑。

---

## 4. volatile 的正确用法

### 用法一：指向硬件寄存器的指针

```c
// 指针本身是 volatile，指向的数据也是 volatile
volatile uint32_t *timer_cnt = (volatile uint32_t *)0x40000024;

// 读取：每次都从 0x40000024 地址读
uint32_t val = *timer_cnt;

// 写入：立刻写入 0x40000024 地址
*timer_cnt = 0;
```

### 用法二：中断中修改的标志变量

```c
volatile uint8_t rx_flag = 0;

void USART1_IRQHandler(void) {
    rx_flag = 1;  // ISR 中设置
}

int main(void) {
    while (1) {
        if (rx_flag) {
            rx_flag = 0;
            process_rx();
        }
    }
}
```

### 用法三：结构体中的寄存器映射

```c
// STM32 标准外设库的典型写法
typedef struct {
    volatile uint32_t CR;      // 控制寄存器
    volatile uint32_t SR;      // 状态寄存器
    volatile uint32_t DR;      // 数据寄存器
} USART_TypeDef;

#define USART1 ((USART_TypeDef *)0x40013800)

// 使用时不需要额外加 volatile
uint8_t data = USART1->DR;
```

### 用法四：volatile 的位置

```c
volatile int x;              // x 是 volatile
volatile int *p;             // p 指向 volatile int（p 本身不是 volatile）
int *volatile p;             // p 本身是 volatile（p 指向的 int 不是）
volatile int *volatile p;    // 两者都是 volatile
```

**嵌入式常用**：`volatile int *p`（指向硬件寄存器的指针）。

---

## 5. volatile 的常见误区

### 误区一：volatile 保证原子性

```c
volatile uint32_t counter = 0;

// 任务A
counter++;  // 读-改-写，不是原子操作！

// 任务B（中断中也可能在改 counter）
counter++;
```

`volatile` 只保证"每次都读内存"，但 `counter++` 是三条指令（读、加、写），中间可能被中断。**需要原子操作或关中断保护**。

### 误区二：volatile 保证内存顺序

```c
volatile int flag = 0;
int data = 0;

// CPU0（生产者）
data = 42;
flag = 1;  // volatile 写

// CPU1（消费者）
while (flag == 0);  // volatile 读
use(data);           // data 可能还没更新！
```

在单核 MCU 上通常没问题（中断不会导致乱序），但在多核系统或带 cache 的 MCU 上，需要**内存屏障**（`__DMB()`）来保证顺序。

### 误区三：所有变量都加 volatile

```c
// 错误：滥用 volatile
volatile int i;
volatile int sum;
for (i = 0; i < 100; i++) {
    sum += i;  // 每次读写都访问内存，性能严重下降
}
```

`volatile` 会阻止编译器优化，只在**确实需要**的地方使用。

### 误区四：volatile 替代锁

```c
// 错误：用 volatile 做多线程同步
volatile int lock = 0;

void enter_critical(void) {
    while (lock == 1);  // 自旋等待
    lock = 1;            // 竞态条件！两个线程可能同时进入
}
```

**volatile 不是锁，不是原子操作，不是内存屏障。** 多线程同步请用硬件支持的原子指令（如 `LDREX`/`STREX`）或 RTOS 提供的互斥量。

---

## 6. STM32 实际应用示例

### 示例 1：等待 USART 发送完成

```c
// STM32F103 USART1 状态寄存器
#define USART1_SR   (*(volatile uint32_t *)0x40013800)
#define USART1_DR   (*(volatile uint32_t *)0x40013804)
#define USART_SR_TXE (1 << 7)  // 发送数据寄存器空

void uart_send_byte(uint8_t byte) {
    // 等待 TXE 标志置位
    while (!(USART1_SR & USART_SR_TXE)) {
        // 没有 volatile，编译器可能只读一次 SR
        // 导致永远等不到 TXE
    }
    USART1_DR = byte;
}
```

### 示例 2：等待 ADC 转换完成

```c
#define ADC1_SR     (*(volatile uint32_t *)0x40012400)
#define ADC1_DR     (*(volatile uint32_t *)0x4001244C)
#define ADC_SR_EOC  (1 << 1)  // 转换结束标志

uint16_t adc_read(void) {
    ADC1_SR |= (1 << 22);         // 启动转换（SWSTART）
    while (!(ADC1_SR & ADC_SR_EOC)) {
        // 等待转换完成
    }
    return (uint16_t)ADC1_DR;      // 读取结果
}
```

### 示例 3：SysTick 中断计时

```c
volatile uint32_t sys_tick = 0;

void SysTick_Handler(void) {
    sys_tick++;
}

uint32_t get_tick(void) {
    return sys_tick;  // 没有 volatile，main 中读到的可能永远是 0
}

void delay_ms(uint32_t ms) {
    uint32_t start = get_tick();
    while ((get_tick() - start) < ms) {
        // 等待
    }
}
```

---

## 7. 检查清单：什么时候需要 volatile？

| 场景 | 需要 volatile？ | 原因 |
|------|----------------|------|
| 硬件寄存器读写 | **必须** | 硬件随时改变值 |
| ISR 修改的变量 | **必须** | 编译器看不到 ISR |
| RTOS 任务间共享变量 | **建议** | 但还需锁/原子操作 |
| DMA 传输的缓冲区 | **必须** | DMA 控制器在修改 |
| 普通局部变量 | **不需要** | 只有当前函数访问 |
| 循环计数器 | **不需要** | 编译器能正确优化 |
| `const` 只读数据 | **不需要** | 值不会变 |

---

## 8. 本章代码结构

```
01-volatile-keyword/
├── README.md              ← 你在这里
├── examples/
│   ├── wrong.c            ← 错误示例（缺少 volatile）
│   ├── correct.c          ← 正确示例（使用 volatile）
│   └── assembly.md        ← 汇编代码对比分析
└── exercises/
    └── README.md          ← 练习题
```

### 编译验证

```bash
# 生成汇编（-O2 优化）
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S examples/wrong.c -o wrong_O2.s
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S examples/correct.c -o correct_O2.s

# 对比差异
diff wrong_O2.s correct_O2.s
```

---

## 9. 知识检查清单

学完本章，你应该能回答：

- [ ] `volatile` 的作用是什么？它告诉编译器什么信息？
- [ ] 为什么 `-O2` 优化会导致没有 `volatile` 的寄存器读取出错？
- [ ] 嵌入式中哪三类场景必须使用 `volatile`？
- [ ] `volatile int *p` 和 `int *volatile p` 的区别是什么？
- [ ] `volatile` 能保证原子性吗？能保证内存顺序吗？
- [ ] 为什么 `counter++` 在中断环境下不安全，即使加了 `volatile`？
- [ ] 如何通过汇编代码验证 `volatile` 是否生效？

---

## 参考资料

- [C11 标准 §6.7.3 volatile](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf)
- [ARM Cortex-M3 Technical Reference Manual](https://developer.arm.com/documentation/ddi0337/latest)
- [Linux Kernel: volatile considered harmful](https://www.kernel.org/doc/html/latest/process/volatile-considered-harmful.html)

---

**下一章**：[第02章 · const、static关键字](../02-const-static/) —— 理解 `const` 的正确用法、`static` 的作用域与生命周期，以及它们在嵌入式中的实际应用。
