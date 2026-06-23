# 第06章 · 编译器优化

> **目标**: 理解 GCC 编译器各级优化选项的含义和副作用，掌握常见优化技术（死代码消除、循环展开、函数内联等）的原理，搞清楚 `volatile` 如何阻止优化以及何时必须使用。
>
> **前置知识**: 第05章（链接过程与启动文件）
>
> **本章难度**: ★★★☆☆

---

## TL;DR

> **30 秒速读**: 编译器优化是把你的 C 代码"改写"成更高效的机器码的过程。`-O0` 不优化（方便调试），`-O2` 是嵌入式发布版的标准选择，`-Os` 优化代码大小（Flash 紧张时用）。优化会删除"无用"代码、展开循环、内联函数——但如果你的代码依赖"每次真的去读内存"（比如硬件寄存器），必须用 `volatile` 告诉编译器"别动这块"。嵌入式最常见的坑：`-O0` 下测试正常，切 `-O2` 发布就出 bug。
>
> **如果只记一件事**: **嵌入式项目始终用 `-O2` 或 `-Os` 编译测试**——不要只在 `-O0` 下验证，否则上线后遇到的优化相关 bug 将极难排查。

---

## 1. 为什么需要了解编译器优化？

在嵌入式开发中，编译器优化直接影响：

- **代码大小**: Flash 空间有限，优化能节省 20%-50% 的代码体积
- **执行速度**: 优化能让关键路径快几倍
- **程序正确性**: 优化可能改变代码行为，尤其是涉及硬件寄存器和中断时

如果你不了解优化，以下问题你将无法回答：

- 为什么 `-O2` 下我的 while 循环变成了死循环？
- 为什么调试时变量值显示 `<optimized out>`？
- 为什么同样的代码 `-O0` 正常、`-O2` 出 bug？
- 什么时候该用 `-Os` 而不是 `-O2`？

---

## 2. GCC 优化级别详解

### 2.1 优化级别总览

| 级别 | 含义 | 代码大小 | 执行速度 | 调试友好 | 嵌入式用途 |
|------|------|----------|----------|----------|------------|
| `-O0` | 无优化 | 最大 | 最慢 | 最好 | 开发调试阶段 |
| `-O1` | 基本优化 | 较小 | 较快 | 较好 | 很少单独使用 |
| `-O2` | 推荐优化 | 小 | 快 | 一般 | **发布版标准选择** |
| `-O3` | 激进优化 | 可能更大 | 最快 | 差 | 很少用于 MCU |
| `-Os` | 优化大小 | **最小** | 较快 | 一般 | Flash 空间紧张时 |
| `-Og` | 调试优化 | 较小 | 较快 | 较好 | 需要调试时 |

### 2.2 各级别详细说明

#### -O0：无优化

```c
// 源代码
int add(int a, int b) {
    int result = a + b;
    return result;
}
```

```asm
@ -O0 汇编输出
add:
    push    {r4, fp, lr}     @ 保存寄存器
    add     fp, sp, #8       @ 设置帧指针
    sub     sp, sp, #12      @ 分配栈空间
    str     r0, [fp, #-16]   @ 存储参数 a
    str     r1, [fp, #-20]   @ 存储参数 b
    ldr     r2, [fp, #-16]   @ 读取 a
    ldr     r3, [fp, #-20]   @ 读取 b
    add     r3, r2, r3       @ a + b
    str     r3, [fp, #-12]   @ 存储 result
    ldr     r3, [fp, #-12]   @ 读取 result
    mov     r0, r3           @ 返回值
    sub     sp, fp, #8       @ 恢复栈
    pop     {r4, fp, pc}     @ 返回
```

**特点**: 每个变量都读写到内存，代码与源码一一对应，调试时变量值随时可见。

#### -O2：推荐优化

```asm
@ -O2 汇编输出
add:
    add     r0, r0, r1       @ 直接相加，结果在 r0
    bx      lr               @ 返回
```

**特点**: 只有 2 条指令！参数直接在寄存器中相加，没有栈操作。

#### -Os：优化大小

```asm
@ -Os 汇编输出（与 -O2 类似，但避免展开等增大体积的优化）
add:
    add     r0, r0, r1
    bx      lr
```

**特点**: 与 `-O2` 类似，但会避免增大代码体积的优化（如激进的循环展开）。

### 2.3 如何选择优化级别？

```
开发调试阶段（需要单步调试、查看变量）
    → 使用 -O0 或 -Og

发布版本（Flash 空间充足）
    → 使用 -O2

发布版本（Flash 空间紧张）
    → 使用 -Os

性能关键代码（极少用于 MCU）
    → 使用 -O3（注意可能增大代码体积）
```

---

## 3. 常见优化技术

### 3.1 死代码消除（Dead Code Elimination）

编译器会删除永远不会执行的代码和永远不会使用的变量。

```c
// 死代码示例
void process_data(uint32_t value) {
    uint32_t unused = value * 2;     // 结果未使用，会被删除
    uint32_t result = value + 10;

    if (0) {                          // 条件永远为假
        do_something();               // 整个 if 块被删除
    }

    if (result > 100) {
        handle_large(result);
    } else {
        handle_small(result);
    }
    // 假设 handle_large 和 handle_small 是空函数 → 也会被删除
}
```

```asm
@ -O2 汇编（假设 handle_large/handle_small 被内联后为空）
process_data:
    bx      lr               @ 整个函数被优化为空！
```

**嵌入式影响**: 如果你写了一段"看起来在做事"的代码，但结果没有被使用，编译器会直接删掉。这在调试时可能让人困惑。

### 3.2 常量折叠与常量传播（Constant Folding & Propagation）

编译器在编译时计算所有能确定的常量表达式。

```c
// 常量折叠
uint32_t x = 100 * 200 + 50;      // 编译时直接算出 20050

// 常量传播
uint32_t a = 42;
uint32_t b = a * 2;                // b = 84，编译时确定
uint32_t c = b + a;                // c = 126，编译时确定
```

```asm
@ -O2 汇编
    ldr     r0, =126           @ 直接加载常量 126
```

**嵌入式影响**: 配置宏、数组大小等在编译时就能确定的值，会被编译器直接替换为常量。

### 3.3 循环展开（Loop Unrolling）

编译器将循环体复制多份，减少循环控制开销。

```c
// 循环展开前
for (int i = 0; i < 4; i++) {
    arr[i] = i;
}
```

```asm
@ -O0 汇编（保留循环）
    mov     r2, #0
.L3:
    str     r2, [r0, r2, lsl #2]   @ arr[i] = i
    add     r2, r2, #1              @ i++
    cmp     r2, #4                  @ i < 4?
    bne     .L3                     @ 继续循环

@ -O2 汇编（展开循环）
    mov     r3, #0
    str     r3, [r0]               @ arr[0] = 0
    mov     r3, #1
    str     r3, [r0, #4]           @ arr[1] = 1
    mov     r3, #2
    str     r3, [r0, #8]           @ arr[2] = 2
    mov     r3, #3
    str     r3, [r0, #12]          @ arr[3] = 3
```

**嵌入式影响**: 展开会增加代码体积（Flash 占用），但减少循环跳转开销。`-Os` 会比 `-O2` 更保守地展开。

### 3.4 函数内联（Function Inlining）

编译器将小函数的代码直接嵌入调用处，消除函数调用开销。

```c
// 内联前
static inline uint32_t square(uint32_t x) {
    return x * x;
}

uint32_t calc(uint32_t a) {
    return square(a) + square(a + 1);
}
```

```asm
@ -O2 汇编（内联后）
calc:
    mul     r2, r0, r0         @ a * a（square(a)）
    add     r3, r0, #1         @ a + 1
    mla     r0, r3, r3, r2     @ (a+1)*(a+1) + a*a
    bx      lr
```

**嵌入式影响**: 内联消除函数调用开销（压栈、跳转、出栈），但可能增大代码体积。用 `static inline` 建议编译器内联。

### 3.5 寄存器分配（Register Allocation）

编译器尽量将频繁使用的变量放在 CPU 寄存器中，而不是每次读写内存。

```c
// 寄存器分配前
uint32_t sum = 0;
for (uint32_t i = 0; i < 1000; i++) {
    sum += data[i];
}
```

```asm
@ -O2 汇编（sum 和 i 都在寄存器中）
    mov     r2, #0               @ sum = 0（r2）
    mov     r3, #0               @ i = 0（r3）
.L3:
    ldr     r4, [r0, r3, lsl #2] @ 读取 data[i]
    add     r2, r2, r4           @ sum += data[i]
    add     r3, r3, #1           @ i++
    cmp     r3, #1000            @ i < 1000?
    bne     .L3
```

**嵌入式影响**: 变量被分配到寄存器后，外部修改（中断、DMA）不会被看到——这就是为什么 ISR 共享变量必须用 `volatile`。

---

## 4. volatile 与优化

### 4.1 volatile 阻止了哪些优化？

| 优化技术 | 没有 volatile | 有 volatile |
|----------|---------------|-------------|
| 寄存器缓存 | 变量值缓存到寄存器，不读内存 | 每次都从内存读取 |
| 删除"无用"读取 | 重复读取同一地址被合并 | 每次读取都保留 |
| 重排读写顺序 | 编译器可自由重排 | volatile 访问之间不重排 |
| 删除"无用"写入 | 连续写入只保留最后一次 | 每次写入都到达内存 |

### 4.2 何时必须用 volatile？

```
必须用 volatile 的场景:
├── 硬件寄存器读写        → 编译器不知道硬件会改变值
├── ISR 修改的变量        → 编译器看不到 ISR 的修改
├── DMA 缓冲区           → DMA 控制器在修改内存
└── 多核/RTOS 共享变量    → 其他核心/任务在修改

不需要 volatile 的场景:
├── 普通局部变量          → 编译器能正确追踪
├── 循环计数器            → 只在当前函数使用
├── const 只读数据        → 值不会变
└── 只有一个函数访问的变量 → 编译器知道所有修改
```

### 4.3 volatile 的性能影响

```c
// 无 volatile：编译器可以优化
uint32_t sum = 0;
for (uint32_t i = 0; i < 1000; i++) {
    sum += data[i];    // sum 在寄存器中累加
}

// 有 volatile：每次都读写内存
volatile uint32_t sum = 0;
for (uint32_t i = 0; i < 1000; i++) {
    sum += data[i];    // sum 每次都从内存读、写回内存
}
```

**性能差异**: 在紧密循环中，不必要的 `volatile` 可能导致 **10 倍以上** 的性能下降。只在真正需要的地方使用 `volatile`。

---

## 5. 汇编级对比：volatile 的效果

### 5.1 实验代码

```c
// 等待硬件标志
void wait_flag_volatile(void) {
    volatile uint32_t *flag = (volatile uint32_t *)0x40000000;
    while (*flag == 0) {
        /* 等待 */
    }
}

void wait_flag_normal(void) {
    uint32_t *flag = (uint32_t *)0x40000000;
    while (*flag == 0) {
        /* 等待 */
    }
}
```

### 5.2 汇编对比

```asm
@ -O2: wait_flag_volatile（正确）
wait_flag_volatile:
    ldr     r3, =0x40000000
.L3:
    ldr     r2, [r3]           @ 每次循环都读内存 ✓
    cmp     r2, #0
    beq     .L3
    bx      lr

@ -O2: wait_flag_normal（错误！）
wait_flag_normal:
    ldr     r3, =0x40000000
    ldr     r2, [r3]           @ 只读一次！
    cmp     r2, #0
    beq     .L3
    bx      lr
.L3:
    b       .L3                @ 死循环！
```

### 5.3 三种情况对比表

| 编译选项 | volatile | 循环内读取次数 | 行为正确？ |
|----------|----------|----------------|------------|
| `-O0` | 无 | 每次都读 | 正确（但性能差） |
| `-O2` | 无 | 只读一次 | **错误**（死循环） |
| `-O2` | 有 | 每次都读 | 正确（最佳实践） |

> **关键结论**: 不要依赖 `-O0` 来"保证正确"——开发时用 `-O0` 测试正常，切到 `-O2` 发布就出 bug，这是嵌入式最常见的坑。

---

## 6. STM32 实际应用

### 6.1 优化级别对 STM32 代码的影响

以 STM32F103（64KB Flash、20KB SRAM）为例：

| 优化级别 | 代码大小 | 说明 |
|----------|----------|------|
| `-O0` | ~45KB | 接近 Flash 上限 |
| `-O2` | ~18KB | 典型发布版本 |
| `-Os` | ~15KB | Flash 紧张时首选 |

### 6.2 常见优化相关 bug

#### Bug 1：寄存器读取被优化掉

```c
// 错误：缺少 volatile
#define GPIOC_IDR (*(uint32_t *)0x40011008)

while (!(GPIOC_IDR & (1 << 13))) {
    // 等待按钮按下
    // -O2 下编译器只读一次 IDR，永远等不到！
}

// 正确：加 volatile
#define GPIOC_IDR (*(volatile uint32_t *)0x40011008)
```

#### Bug 2：延时循环被优化掉

```c
// 错误：空循环被删除
void delay(void) {
    for (uint32_t i = 0; i < 100000; i++) {
        // 空循环 — -O2 下整个循环被删除！
    }
}

// 正确：使用 volatile 计数器
void delay(void) {
    volatile uint32_t i;
    for (i = 0; i < 100000; i++) {
        // volatile 阻止删除
    }
}

// 更好：使用 SysTick 定时器
void delay_ms(uint32_t ms) {
    volatile uint32_t *SCB_SHPR3 = (volatile uint32_t *)0xE000ED20;
    // ... 使用硬件定时器 ...
}
```

#### Bug 3：多读取被合并

```c
// 错误：两次读取被合并为一次
uint32_t *status_reg = (uint32_t *)0x40013800;
uint32_t sr1 = *status_reg;    // 读状态
// ... 某些操作 ...
uint32_t sr2 = *status_reg;    // 编译器认为值没变，直接用 sr1

// 正确：每次读取都是独立的
volatile uint32_t *status_reg = (volatile uint32_t *)0x40013800;
```

### 6.3 推荐的编译选项

```bash
# 开发调试
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -O0 -g -std=c99 main.c -o main.elf

# 发布版本（推荐）
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -O2 -std=c99 main.c -o main.elf

# Flash 紧张
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -Os -std=c99 main.c -o main.elf

# 查看优化效果
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -O2 -S main.c -o main.s
arm-none-eabi-objdump -d main.elf > main.dis
```

---

## 7. 代码示例

本章的 `examples/` 目录包含：

| 文件 | 说明 |
|------|------|
| `volatile-optim.c` | volatile 与优化的对比实验 |
| `dead-code.c` | 死代码消除示例 |
| `inline-vs-macro.c` | inline 函数与宏的对比 |

### 编译验证

```bash
cd examples/

# 编译 volatile 示例
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -S volatile-optim.c -o volatile_O0.s
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S volatile-optim.c -o volatile_O2.s

# 编译死代码示例
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S dead-code.c -o dead_O2.s

# 编译 inline 示例
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S inline-vs-macro.c -o inline_O2.s

# 对比差异
diff volatile_O0.s volatile_O2.s
```

---

## 8. 关键概念总结

| 概念 | 说明 |
|------|------|
| `-O0` | 无优化，方便调试，代码最大最慢 |
| `-O2` | 推荐优化级别，平衡大小和速度 |
| `-Os` | 优化大小，Flash 紧张时使用 |
| `-Og` | 调试优化，保留部分优化同时方便调试 |
| 死代码消除 | 删除不会执行的代码和未使用的变量 |
| 常量折叠 | 编译时计算常量表达式 |
| 循环展开 | 复制循环体减少循环控制开销 |
| 函数内联 | 将小函数代码嵌入调用处 |
| 寄存器分配 | 将频繁使用的变量放在寄存器中 |
| `volatile` | 阻止编译器对特定变量做优化 |

---

## 9. 自检清单

完成本章后，你应该能够回答以下问题：

- [ ] `-O0`、`-O2`、`-Os`、`-Og` 各自的特点和适用场景是什么？
- [ ] 什么是死代码消除？举一个嵌入式中的实际例子。
- [ ] 循环展开的优缺点是什么？`-O2` 和 `-Os` 对展开的态度有何不同？
- [ ] 函数内联如何影响代码大小和执行速度？
- [ ] 为什么 `-O2` 下没有 `volatile` 的寄存器读取会出错？
- [ ] `volatile` 阻止了哪些优化？对性能有什么影响？
- [ ] 为什么嵌入式项目不能只在 `-O0` 下测试？
- [ ] 如何查看编译器对某段代码的优化结果？
- [ ] 空的延时循环为什么会被删除？如何正确实现延时？
- [ ] `static inline` 和 `#define` 宏各有什么优缺点？

---

## 10. 练习

详见 [exercises/README.md](exercises/README.md)。

---

## 11. 延伸阅读

- [GCC Manual: Optimize Options](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html) — GCC 优化选项完整参考
- [ARM Cortex-M3 Technical Reference Manual](https://developer.arm.com/documentation/ddi0337/latest) — 指令集和流水线
- [C11 Standard §5.1.2.3 Program execution](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf) — 优化的语义基础

---

**下一章**: [第07章 · 调试技术](../07-debugging/) — 掌握 assert、GDB 调试、常见 bug 排查方法。
