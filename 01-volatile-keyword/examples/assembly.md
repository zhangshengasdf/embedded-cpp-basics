# 汇编代码对比分析

> 本文件展示 `wrong.c` 和 `correct.c` 在不同优化级别下的汇编输出，
> 帮助你从底层理解 `volatile` 的作用。

## 编译命令

```bash
# 生成汇编文件
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -S wrong.c -o wrong_O0.s
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S wrong.c -o wrong_O2.s
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S correct.c -o correct_O2.s
```

---

## 场景一：定时器寄存器等待

### 源代码

```c
// wrong.c
uint32_t *timer_cnt = (uint32_t *)0x40000024;
while (*timer_cnt < 1000u) { }

// correct.c
volatile uint32_t *timer_cnt = (volatile uint32_t *)0x40000024;
while (*timer_cnt < 1000u) { }
```

### wrong.c -O0（无优化）

```asm
wait_timer_wrong:
    @ 函数入口
    push    {r7, lr}
    add     r7, sp, #0

    @ 加载寄存器地址到 r3
    ldr     r3, .L3         @ r3 = 0x40000024

.L2:
    @ 每次循环都从 [r3] 读取（-O0 不优化，行为正确）
    ldr     r3, [r7, #4]    @ 从栈上读取 timer_cnt 的值
    ldr     r2, [r3]        @ 从 0x40000024 读取硬件值
    ldr     r3, .L3+4       @ r3 = 1000
    cmp     r2, r3          @ 比较
    bcc     .L2             @ 小于则继续循环

    @ 函数返回
    pop     {r7, pc}

.L3:
    .word   0x40000024
    .word   1000
```

**分析**：`-O0` 下，`ldr r2, [r3]` 在循环体内，每次都从内存读取。行为正确。

### wrong.c -O2（有优化，无 volatile）—— 错误！

```asm
wait_timer_wrong:
    @ 加载地址
    ldr     r3, .L3         @ r3 = 0x40000024

    @ 只读一次！
    ldr     r2, [r3]        @ r2 = *0x40000024（只执行一次）

    @ 比较
    cmp     r2, #999        @ 与 999 比较（编译器优化为立即数）
    bhi     .L1             @ 大于则跳到返回（退出循环）

.L2:
    @ 死循环！直接跳回自己
    b       .L2             @ 永远卡在这里

.L1:
    @ 函数返回（永远到不了这里，如果首次读到 < 1000）
    bx      lr

.L3:
    .word   0x40000024
```

**分析**：
- `ldr r2, [r3]` 被移到了循环**外面**，只执行一次
- 循环体内没有内存读取指令，只有 `b .L2`（无条件跳转到自己）
- 如果硬件寄存器初始值 < 1000，程序**永远死循环**
- 即使硬件后来更新了寄存器值，CPU 也不会重新读取

### correct.c -O2（有优化 + volatile）—— 正确！

```asm
wait_timer_correct:
    @ 加载地址
    ldr     r3, .L3         @ r3 = 0x40000024

.L2:
    @ 每次循环都从 [r3] 读取（volatile 强制）
    ldr     r2, [r3]        @ r2 = *0x40000024（每次都执行）
    cmp     r2, #999        @ 比较
    bcc     .L2             @ 小于则继续循环

    @ 函数返回
    bx      lr

.L3:
    .word   0x40000024
```

**分析**：
- `ldr r2, [r3]` 在循环**内部**，每次迭代都执行
- 当硬件更新寄存器值 >= 1000 时，循环正确退出
- `volatile` 成功阻止了编译器的"优化"

### 对比总结（场景一）

| 特征 | wrong.c -O0 | wrong.c -O2 | correct.c -O2 |
|------|-------------|-------------|---------------|
| `ldr` 在循环内？ | 是 | **否**（只读一次） | 是 |
| 死循环风险？ | 无 | **有** | 无 |
| 性能 | 差（每次都读） | 好（但行为错误） | 好（且行为正确） |

---

## 场景二：中断标志等待

### 源代码

```c
// wrong.c
static uint8_t rx_flag = 0;
void wait_for_rx_wrong(void) {
    while (rx_flag == 0u) { }
    rx_flag = 0;
}

// correct.c
static volatile uint8_t rx_flag = 0;
void wait_for_rx_correct(void) {
    while (rx_flag == 0u) { }
    rx_flag = 0;
}
```

### wrong.c -O2（错误！）

```asm
wait_for_rx_wrong:
    @ 加载 rx_flag 的地址
    ldr     r3, .L3         @ r3 = &rx_flag

    @ 只读一次！
    ldrb    r2, [r3]        @ r2 = rx_flag（只执行一次，字节加载）

    @ 比较
    cmp     r2, #0
    bne     .L2             @ 非零则跳到清零

.L1:
    @ 死循环
    b       .L1

.L2:
    @ 清零并返回
    strb    r2, [r3]        @ rx_flag = 0（注意：这里用的是 r2，不是 #0）
    bx      lr

.L3:
    .word   rx_flag
```

**分析**：
- `ldrb r2, [r3]` 只执行一次
- 如果 ISR 在 `ldrb` 之后才设置 `rx_flag = 1`，程序永远读到 0
- 即使程序进入了 `.L2` 分支，`strb r2, [r3]` 写入的是缓存的旧值，不是真正的 0

### correct.c -O2（正确！）

```asm
wait_for_rx_correct:
    @ 加载 rx_flag 的地址
    ldr     r3, .L3         @ r3 = &rx_flag

.L2:
    @ 每次都读取（volatile）
    ldrb    r2, [r3]        @ r2 = rx_flag（每次循环都执行）
    cmp     r2, #0
    beq     .L2             @ 为零则继续循环

    @ 清零并返回
    movs    r2, #0
    strb    r2, [r3]        @ rx_flag = 0
    bx      lr

.L3:
    .word   rx_flag
```

**分析**：
- `ldrb r2, [r3]` 在循环体内，每次迭代都从内存读取
- 当 ISR 设置 `rx_flag = 1` 后，下一次循环就能检测到
- 清零操作用 `movs r2, #0` + `strb`，正确写入 0

---

## 场景四：USART 状态寄存器轮询

### 源代码

```c
// wrong.c
uint32_t *sr = (uint32_t *)0x40013800;
while (!(*sr & (1u << 7))) { }

// correct.c
volatile uint32_t *sr = (volatile uint32_t *)0x40013800;
while (!(*sr & (1u << 7))) { }
```

### wrong.c -O2（错误！）

```asm
uart_send_byte_wrong:
    push    {r4, lr}
    mov     r4, r0          @ 保存 byte 参数

    @ 加载 SR 地址
    ldr     r3, .L4         @ r3 = 0x40013800

    @ 只读一次 SR！
    ldr     r2, [r3]        @ r2 = *0x40013800（只执行一次）
    tst     r2, #128        @ 测试 TXE 位（bit 7）
    beq     .L2             @ TXE=0 则跳到死循环

.L3:
    @ TXE=1，发送数据
    ldr     r3, .L4+4       @ r3 = 0x40013804
    strb    r4, [r3]        @ *DR = byte
    pop     {r4, pc}

.L2:
    @ 死循环！
    b       .L2

.L4:
    .word   0x40013800      @ USART1_SR
    .word   0x40013804      @ USART1_DR
```

**分析**：
- SR 只读一次，如果当时 TXE 还没置位，程序死循环
- 即使 USART 硬件后来将 TXE 置位，CPU 也不会重新读取

### correct.c -O2（正确！）

```asm
uart_send_byte_correct:
    push    {r4, lr}
    mov     r4, r0          @ 保存 byte 参数

    @ 加载 SR 地址
    ldr     r3, .L4         @ r3 = 0x40013800

.L2:
    @ 每次都读取 SR（volatile）
    ldr     r2, [r3]        @ r2 = *0x40013800（每次循环都执行）
    tst     r2, #128        @ 测试 TXE 位
    beq     .L2             @ TXE=0 则继续循环

    @ TXE=1，发送数据
    ldr     r3, .L4+4       @ r3 = 0x40013804
    strb    r4, [r3]        @ *DR = byte
    pop     {r4, pc}

.L4:
    .word   0x40013800
    .word   0x40013804
```

**分析**：
- `ldr r2, [r3]` 在循环体内，每次迭代都读取 USART 状态
- 当硬件将 TXE 置位时，循环正确退出，数据被发送

---

## 核心结论

### 1. 编译器优化的本质

编译器优化的核心假设是：**如果一个变量在当前函数中没有被赋值，那么它的值不会改变。**

对于普通变量，这个假设是合理的。但对于硬件寄存器和 ISR 共享变量，这个假设**不成立**。

### 2. volatile 的作用

`volatile` 禁止编译器做出上述假设，强制每次访问都从内存读取/写入。

### 3. 为什么 -O0 "看起来正常"

`-O0` 不做任何优化，所有变量每次都从内存读写。所以代码在 `-O0` 下"正常工作"，但这不是因为代码写得对，而是因为没有优化。

### 4. 嵌入式开发的教训

> **永远在目标优化级别（通常是 -O2 或 -Os）下测试代码。**
> 不要在 -O0 下验证功能就认为代码正确。

### 5. 一句话总结

| 优化级别 | 有 volatile | 无 volatile |
|----------|-------------|-------------|
| -O0 | 正确 | 正确（但不是因为代码对） |
| -O2 | 正确 | **可能死循环** |
| -Os | 正确 | **可能死循环** |
