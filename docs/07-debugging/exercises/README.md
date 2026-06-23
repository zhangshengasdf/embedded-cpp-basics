# 第07章练习题

> **目标**：掌握嵌入式调试技术，能独立使用断言、GDB 和 HardFault Handler 定位和修复 bug。

---

## 基础练习

### 练习 1：实现自定义 assert 宏

**任务**：实现一个 `MY_ASSERT` 宏，满足以下要求：
- [ ] 接受一个表达式作为参数
- [ ] 表达式为假时调用 `assert_failed(file, line)` 函数
- [ ] 在 `NDEBUG` 定义时，宏变成空操作（零开销）
- [ ] 使用 `do { ... } while (0)` 包装，确保在 if/else 中安全使用

**参考框架**：

```c
#include <stdint.h>

void assert_failed(const char *file, uint32_t line) {
    (void)file;
    (void)line;
    while (1);  /* 停机 */
}

/* TODO: 实现 MY_ASSERT 宏 */
/* 提示：使用 #ifndef NDEBUG 检查是否为调试模式 */

/* 测试代码 */
void test_assert(uint8_t value) {
    MY_ASSERT(value <= 100);  /* 应该通过 */
    MY_ASSERT(value <= 50);   /* 如果 value > 50，应该触发 */
}
```

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

void assert_failed(const char *file, uint32_t line) {
    (void)file;
    (void)line;
    while (1);
}

#ifndef NDEBUG
  #define MY_ASSERT(expr) \
      do { \
          if (!(expr)) { \
              assert_failed(__FILE__, __LINE__); \
          } \
      } while (0)
#else
  #define MY_ASSERT(expr) ((void)0)
#endif

void test_assert(uint8_t value) {
    MY_ASSERT(value <= 100);  /* 通过 */
    MY_ASSERT(value <= 50);   /* value=75 时触发 */
}
```

**关键点**：
1. `do { ... } while (0)` 确保宏在 if/else 中行为正确
2. `#ifndef NDEBUG` 条件编译，生产环境零开销
3. `__FILE__` 和 `__LINE__` 是编译器预定义宏，自动替换为文件名和行号

</details>

---

### 练习 2：GDB 基本命令练习

**任务**：使用 GDB 调试以下程序，回答问题。

```c
#include <stdint.h>

uint32_t mystery(uint32_t n) {
    uint32_t result = 0;
    for (uint32_t i = 1; i <= n; i++) {
        result += i;
    }
    return result;
}

int main(void) {
    uint32_t x = 10;
    uint32_t y = mystery(x);
    uint32_t z = y * 2;
    return 0;
}
```

**编译**：
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -g exercise2.c -o exercise2.elf
arm-none-eabi-gdb exercise2.elf
```

**GDB 任务**：
1. 在 `main` 函数设断点并运行
2. 在 `mystery` 函数设断点
3. 单步执行 `mystery` 函数，观察 `result` 和 `i` 的变化
4. 使用 `backtrace` 查看调用栈
5. 使用 `info locals` 查看所有局部变量

**问题**：
1. `mystery(10)` 的返回值是多少？
2. 这个函数计算的是什么数学公式？
3. 在 `mystery` 函数执行到 `i=5` 时，`result` 的值是多少？

<details>
<summary>参考答案</summary>

**GDB 操作步骤**：
```bash
(gdb) break main
(gdb) run
(gdb) next                    # 执行到 mystery 调用
(gdb) step                    # 进入 mystery 函数
(gdb) break mystery if i==5   # 条件断点：i=5 时中断
(gdb) continue
(gdb) print result            # 查看 result
(gdb) info locals             # 查看所有局部变量
(gdb) backtrace               # 查看调用栈
(gdb) finish                  # 执行到函数返回
(gdb) print $r0               # 返回值在 r0 寄存器
```

**答案**：
1. `mystery(10)` = 1+2+3+4+5+6+7+8+9+10 = **55**
2. 计算 1 到 n 的和：`n*(n+1)/2`
3. 当 `i=5` 时，`result` = 1+2+3+4+5 = **15**

</details>

---

### 练习 3：查看内存和寄存器

**任务**：使用 GDB 的内存查看命令，分析以下代码的内存布局。

```c
#include <stdint.h>

typedef struct {
    uint32_t id;
    uint8_t  type;
    uint8_t  flags;
    uint16_t value;
} packet_t;

int main(void) {
    packet_t pkt;
    pkt.id    = 0x12345678;
    pkt.type  = 0xAB;
    pkt.flags = 0xCD;
    pkt.value = 0xEF01;
    return 0;
}
```

**GDB 任务**：
1. 使用 `print pkt` 查看结构体内容
2. 使用 `print &pkt` 查看结构体地址
3. 使用 `x/8xb &pkt` 以字节查看结构体内存
4. 使用 `x/2xw &pkt` 以 32 位字查看

**问题**：
1. 结构体占多少字节？为什么？
2. 内存中的字节序是什么？（大端还是小端？）
3. `type` 和 `flags` 之间有填充字节吗？

<details>
<summary>参考答案</summary>

**GDB 操作**：
```bash
(gdb) break main
(gdb) run
(gdb) next  # 执行到赋值完成后
(gdb) print pkt
(gdb) print sizeof(pkt)
(gdb) print &pkt
(gdb) x/8xb &pkt
(gdb) x/2xw &pkt
```

**答案**：
1. 结构体占 **8 字节**。布局：id(4) + type(1) + flags(1) + padding(2) = 8。`value` 是 `uint16_t`，需要 2 字节对齐，所以 `type` 和 `flags` 后面有 0 字节填充，然后 `value` 紧跟其后（2字节）。总计 4+1+1+2 = 8。

2. Cortex-M 是**小端**（Little-Endian）。`id = 0x12345678` 在内存中存储为 `78 56 34 12`。

3. `type` 和 `flags` 之间**没有填充**（都是单字节，紧挨着）。填充在 `flags` 和 `value` 之间。

</details>

---

### 练习 4：识别崩溃原因

**任务**：阅读以下代码，找出每个函数中的 bug，并说明会导致什么类型的崩溃。

```c
#include <stdint.h>

/* 函数 A */
void func_a(void) {
    uint32_t *ptr = NULL;
    *ptr = 42;
}

/* 函数 B */
void func_b(void) {
    uint32_t arr[4];
    arr[10] = 100;  /* 索引 10 超出范围 */
}

/* 函数 C */
void func_c(void) {
    uint32_t *ptr;
    *ptr = 42;  /* 未初始化的指针 */
}

/* 函数 D */
uint32_t func_d(void) {
    uint32_t local = 100;
    return (uint32_t)&local;  /* 返回局部变量地址 */
}

/* 函数 E */
uint32_t func_e(uint32_t n) {
    return func_e(n - 1);  /* 无限递归 */
}
```

<details>
<summary>参考答案</summary>

| 函数 | Bug | 崩溃类型 | 说明 |
|------|-----|---------|------|
| func_a | 解引用 NULL 指针 | HardFault (DACCVIOL) | 写入地址 0x00000000 |
| func_b | 数组越界写入 | 未定义行为 | 可能覆盖栈上的其他变量，导致后续崩溃 |
| func_c | 未初始化指针 | HardFault | 指针值随机，可能指向任意地址 |
| func_d | 返回局部变量地址 | 未定义行为 | 函数返回后栈帧失效，调用者读到垃圾值 |
| func_e | 无限递归 | 栈溢出 → HardFault (MSTKERR) | 栈空间用完 |

**调试方法**：
- func_a: GDB 查看 `ptr` 的值为 0
- func_b: GDB 设置 `watch arr[4]` 检测越界写入
- func_c: GDB 查看 `ptr` 的值是随机的
- func_d: 编译器 `-Wall` 会警告 "address of local variable returned"
- func_e: GDB `backtrace` 会看到很深的调用栈

</details>

---

### 练习 5：使用 assert 守卫函数参数

**任务**：为以下函数添加 assert 检查，确保参数有效性。

```c
#include <stdint.h>

/* TODO: 为每个函数添加 assert 检查 */

/* 设置 GPIO 引脚模式 */
void gpio_set_mode(uint8_t port, uint8_t pin, uint8_t mode) {
    /* port: 0-7 (A-H) */
    /* pin: 0-15 */
    /* mode: 0-3 */
    /* TODO: 添加 assert */
}

/* 设置 UART 波特率 */
void uart_set_baudrate(uint32_t baudrate) {
    /* 常用波特率：9600, 19200, 38400, 57600, 115200 */
    /* TODO: 添加 assert（波特率不能为 0） */
}

/* 设置 PWM 频率和占空比 */
void pwm_set(uint32_t freq, uint8_t duty) {
    /* freq: 1-100000 Hz */
    /* duty: 0-100% */
    /* TODO: 添加 assert */
}

/* 内存复制 */
void my_memcpy(uint8_t *dst, const uint8_t *src, uint32_t len) {
    /* TODO: 添加 assert（指针非空，长度大于 0） */
}
```

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

#define my_assert(expr) \
    do { \
        if (!(expr)) { \
            while (1); \
        } \
    } while (0)

void gpio_set_mode(uint8_t port, uint8_t pin, uint8_t mode) {
    my_assert(port <= 7);   /* GPIO 端口 A-H */
    my_assert(pin <= 15);   /* 引脚 0-15 */
    my_assert(mode <= 3);   /* 模式 0-3 */
    /* ... */
}

void uart_set_baudrate(uint32_t baudrate) {
    my_assert(baudrate > 0);  /* 波特率不能为 0 */
    my_assert(baudrate <= 115200);  /* 常见最大值 */
    /* ... */
}

void pwm_set(uint32_t freq, uint8_t duty) {
    my_assert(freq >= 1 && freq <= 100000);
    my_assert(duty <= 100);
    /* ... */
}

void my_memcpy(uint8_t *dst, const uint8_t *src, uint32_t len) {
    my_assert(dst != NULL);
    my_assert(src != NULL);
    my_assert(len > 0);
    /* ... */
}
```

</details>

---

## 进阶练习

### 练习 6：实现栈溢出检测

**任务**：实现一个栈溢出检测系统，包括：
- [ ] 栈初始化时填充哨兵值
- [ ] 检查哨兵值是否被覆盖
- [ ] 计算栈使用量

**要求**：使用"栈涂色"技术（Stack Painting）。

**参考框架**：

```c
#include <stdint.h>

#define STACK_SIZE       1024
#define CANARY_VALUE     0xDEADBEEF

static uint32_t stack_mem[STACK_SIZE / 4];

/* TODO: 实现以下函数 */

/* 用 CANARY_VALUE 填充栈 */
void stack_init(void);

/* 检查栈是否溢出（返回被覆盖的字节数，0=正常） */
uint32_t stack_check_overflow(void);

/* 获取栈已使用的字节数 */
uint32_t stack_get_usage(void);
```

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

#define STACK_SIZE     1024
#define CANARY_VALUE   0xDEADBEEF

static uint32_t stack_mem[STACK_SIZE / 4];

/* 初始化：用哨兵值填充整个栈区域 */
void stack_init(void) {
    for (uint32_t i = 0; i < STACK_SIZE / 4; i++) {
        stack_mem[i] = CANARY_VALUE;
    }
}

/* 检查溢出：从栈底向上扫描，找到第一个被覆盖的位置 */
uint32_t stack_check_overflow(void) {
    for (uint32_t i = 0; i < STACK_SIZE / 4; i++) {
        if (stack_mem[i] != CANARY_VALUE) {
            /* 找到被覆盖的位置 */
            return (STACK_SIZE / 4 - i) * 4;  /* 返回被覆盖的字节数 */
        }
    }
    return 0;  /* 栈底未被触及 */
}

/* 获取已使用量 */
uint32_t stack_get_usage(void) {
    uint32_t unused = 0;
    for (uint32_t i = STACK_SIZE / 4; i > 0; i--) {
        if (stack_mem[i - 1] == CANARY_VALUE) {
            unused++;
        } else {
            break;
        }
    }
    return STACK_SIZE - unused * 4;
}
```

**原理**：
1. 启动时用 `0xDEADBEEF` 填充整个栈区域
2. 函数调用时，栈从高地址向低地址增长，覆盖哨兵值
3. 检查时从低地址向上扫描，找到第一个非哨兵值的位置
4. 该位置以上的区域就是已使用的栈空间

</details>

---

### 练习 7：实现 HardFault 诊断

**任务**：完善 HardFault_Handler，实现以下功能：
- [ ] 提取崩溃时的 PC、LR、SP 值
- [ ] 读取并解析 CFSR 寄存器
- [ ] 判断具体的故障类型
- [ ] 提供 GDB 调试指引

**参考框架**：

```c
#include <stdint.h>

/* CFSR 位域定义 */
#define CFSR_IACCVIOL   (1 << 0)
#define CFSR_DACCVIOL   (1 << 1)
#define CFSR_MSTKERR    (1 << 4)
#define CFSR_IBUSERR    (1 << 8)
#define CFSR_PRECISERR  (1 << 9)
#define CFSR_UNDEFINSTR (1 << 16)
#define CFSR_DIVBYZERO  (1 << 25)

/* 故障信息结构体 */
typedef struct {
    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t r12;
    uint32_t lr;
    uint32_t pc;    /* 崩溃位置 */
    uint32_t xpsr;
    uint32_t cfsr;
    uint32_t hfsr;
    uint32_t mmfar;
    uint32_t bfar;
} fault_info_t;

/* TODO: 实现 HardFault Handler */
void HardFault_Handler(void) {
    /* 1. 获取栈指针 */
    /* 2. 提取寄存器值 */
    /* 3. 读取故障状态寄存器 */
    /* 4. 判断故障类型 */
    /* 5. 停机 */
}
```

<details>
<summary>参考答案</summary>

```c
#include <stdint.h>

#define CFSR_IACCVIOL    (1U << 0)
#define CFSR_DACCVIOL    (1U << 1)
#define CFSR_MSTKERR     (1U << 4)
#define CFSR_IBUSERR     (1U << 8)
#define CFSR_PRECISERR   (1U << 9)
#define CFSR_UNDEFINSTR  (1U << 16)
#define CFSR_DIVBYZERO   (1U << 25)

static volatile fault_info_t last_fault;

void HardFault_Handler(void) {
    volatile uint32_t *sp;
    __asm__ volatile (
        "tst lr, #4\n"
        "ite eq\n"
        "mrseq %0, msp\n"
        "mrsne %0, psp\n"
        : "=r"(sp)
    );

    /* 提取栈帧中的寄存器 */
    last_fault.r0  = sp[0];
    last_fault.r1  = sp[1];
    last_fault.r2  = sp[2];
    last_fault.r3  = sp[3];
    last_fault.r12 = sp[4];
    last_fault.lr  = sp[5];
    last_fault.pc  = sp[6];   /* 崩溃指令地址 */
    last_fault.xpsr = sp[7];

    /* 读取故障寄存器 */
    last_fault.cfsr  = *(volatile uint32_t *)0xE000ED28;
    last_fault.hfsr  = *(volatile uint32_t *)0xE000ED2C;
    last_fault.mmfar = *(volatile uint32_t *)0xE000ED34;
    last_fault.bfar  = *(volatile uint32_t *)0xE000ED38;

    /* 判断故障类型（可以通过 UART 输出或 LED 指示） */
    uint32_t cfsr = last_fault.cfsr;

    if (cfsr & CFSR_DACCVIOL) {
        /* 数据访问违规——通常是非法指针 */
        /* 如果 BFARVALID 位有效，BFAR 包含非法地址 */
    }
    if (cfsr & CFSR_MSTKERR) {
        /* 入栈错误——很可能是栈溢出 */
    }
    if (cfsr & CFSR_UNDEFINSTR) {
        /* 未定义指令——可能是跳转到了数据区域 */
    }
    if (cfsr & CFSR_DIVBYZERO) {
        /* 除零错误 */
    }

    /* 停机等待调试器 */
    while (1);
}
```

**调试流程**：
1. 程序崩溃进入 `HardFault_Handler`
2. 用 GDB 连接，查看 `last_fault.pc` → 崩溃指令
3. 查看 `last_fault.cfsr` → 故障类型
4. 如果是 DACCVIOL，查看 `last_fault.bfar` → 非法地址
5. 在 GDB 中 `info line *last_fault.pc` → 对应源码行

</details>

---

### 练习 8：综合调试挑战

**任务**：以下代码有多个 bug，请找出并修复所有问题。

```c
#include <stdint.h>

/* 全环缓冲区 */
#define BUF_SIZE 8
static uint8_t ring_buf[BUF_SIZE];
static uint8_t head = 0;
static uint8_t tail = 0;

/* Bug 1: 没有检查缓冲区满 */
void ring_put(uint8_t data) {
    ring_buf[head] = data;
    head = (head + 1) % BUF_SIZE;  /* Bug 2: 可能覆盖未读数据 */
}

/* Bug 3: 没有检查缓冲区空 */
uint8_t ring_get(void) {
    uint8_t data = ring_buf[tail];
    tail = (tail + 1) % BUF_SIZE;
    return data;
}

/* Bug 4: 野指针风险 */
void process_packet(uint8_t *pkt) {
    uint32_t len = pkt[0];     /* Bug 5: 没有检查 pkt 是否为 NULL */
    for (uint32_t i = 0; i < len; i++) {
        ring_put(pkt[i]);      /* Bug 6: 没有检查 len 是否合理 */
    }
}

/* Bug 7: 栈上大数组 */
void big_operation(void) {
    uint8_t temp[512];         /* 如果栈只有 256 字节，这里溢出 */
    temp[0] = 0xAA;
}
```

<details>
<summary>参考答案</summary>

**Bug 列表和修复**：

```c
#include <stdint.h>

#define BUF_SIZE 8
static uint8_t ring_buf[BUF_SIZE];
static volatile uint8_t head = 0;  /* 修复：volatile（可能在中断中使用） */
static volatile uint8_t tail = 0;

/* 辅助函数：检查缓冲区是否满 */
static uint8_t ring_is_full(void) {
    return ((head + 1) % BUF_SIZE) == tail;
}

/* 辅助函数：检查缓冲区是否空 */
static uint8_t ring_is_empty(void) {
    return head == tail;
}

/* 修复 Bug 1 & 2：添加满检查，返回错误码 */
int8_t ring_put(uint8_t data) {
    if (ring_is_full()) {
        return -1;  /* 缓冲区满，拒绝写入 */
    }
    ring_buf[head] = data;
    head = (head + 1) % BUF_SIZE;
    return 0;
}

/* 修复 Bug 3：添加空检查 */
int8_t ring_get(uint8_t *data) {
    if (ring_is_empty()) {
        return -1;  /* 缓冲区空 */
    }
    *data = ring_buf[tail];
    tail = (tail + 1) % BUF_SIZE;
    return 0;
}

/* 修复 Bug 4, 5, 6：添加指针检查和长度限制 */
#define MAX_PKT_LEN  64

int8_t process_packet(const uint8_t *pkt) {
    if (pkt == NULL) {         /* 修复 Bug 5 */
        return -1;
    }

    uint32_t len = pkt[0];
    if (len > MAX_PKT_LEN) {  /* 修复 Bug 6 */
        return -2;
    }

    for (uint32_t i = 0; i < len; i++) {
        if (ring_put(pkt[i]) != 0) {  /* 检查返回值 */
            return -3;  /* 缓冲区满 */
        }
    }
    return 0;
}

/* 修复 Bug 7：使用静态缓冲区或限制大小 */
void big_operation(void) {
    static uint8_t temp[512];  /* 使用 static，不占栈空间 */
    /* 或者：uint8_t temp[64];  使用小数组 */
    temp[0] = 0xAA;
}
```

**总结**：
| Bug | 问题 | 修复 |
|-----|------|------|
| 1 | 没有检查缓冲区满 | `ring_is_full()` 检查 |
| 2 | 满时覆盖未读数据 | 满时返回错误 |
| 3 | 没有检查缓冲区空 | `ring_is_empty()` 检查 |
| 4 | 野指针风险 | 函数内检查 NULL |
| 5 | 未检查 pkt 指针 | `if (pkt == NULL)` |
| 6 | 未限制 len | 添加最大长度限制 |
| 7 | 栈上大数组 | 改用 static 或减小大小 |

</details>

---

## 思考题

1. **为什么 assert 在生产环境中应该被禁用？**
   - 提示：考虑 assert 失败导致停机对用户体验的影响

2. **GDB 的 `next` 和 `step` 命令有什么区别？在什么场景下用哪个？**
   - 提示：函数调用时是否"进入"函数内部

3. **HardFault 和 MemManage Fault 有什么区别？**
   - 提示：MPU 的作用，以及各自的触发条件

4. **为什么在嵌入式中不推荐使用递归？如果必须用，应该如何保护？**
   - 提示：栈空间有限，递归深度不可预测

---

**下一章**：[第08章 · 原子操作与内存屏障](../08-atomic-memory-barriers/) —— 理解原子操作、内存屏障，确保多线程/中断环境下的代码正确性。
