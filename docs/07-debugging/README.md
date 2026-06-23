# 第07章 · 调试技术

> **目标**：掌握嵌入式调试的核心技术，包括断言机制、GDB远程调试、常见崩溃问题排查。学完本章，你将能独立定位和修复大多数嵌入式C/C++ bug。
> **前置知识**：[第06章 · 编译器优化](../06-compiler-optimization/)

## TL;DR

> **30 秒速读**：嵌入式调试三大支柱——**断言（Assert）** 在开发阶段捕获非法状态，**GDB** 提供断点/单步/内存检查能力，**HardFault Handler** 在硬件异常时保存现场。常见 bug 类型包括：段错误（访问非法地址）、栈溢出（递归太深或局部变量太大）、野指针（未初始化或已释放的指针）、HardFault（访问禁用内存区域或对齐错误）。掌握这些技术，你就能从"程序不工作不知道为什么"进化到"看到现象就知道问题在哪"。
>
> **如果只记一件事**：**永远不要裸跑代码——用断言守住每个函数的前置条件，用 GDB 在崩溃点看现场。**

---

## 1. 断言（Assert）——开发阶段的安全网

### 什么是断言？

断言是一种"如果条件不满足就立刻停止程序"的机制。它的作用是在开发阶段**尽早发现 bug**，而不是让错误悄悄传播到后面才爆发。

```c
#include <assert.h>

void divide(int a, int b) {
    assert(b != 0);  // 如果 b=0，程序立刻停止并报告文件名和行号
    int result = a / b;
}
```

### 标准 assert 的用法

```c
#include <assert.h>
#include <stdint.h>

/* 基本用法：检查函数参数 */
void set_pwm_duty(uint8_t duty) {
    assert(duty <= 100);  // 占空比不能超过 100%
    /* 设置 PWM 寄存器 */
}

/* 检查指针有效性 */
void process_data(uint8_t *buf, uint32_t len) {
    assert(buf != NULL);  // 缓冲区指针不能为空
    assert(len > 0);      // 长度必须大于 0
    /* 处理数据 */
}
```

**assert 失败时的输出**：
```
assert-demo.c:15: set_pwm_duty: Assertion `duty <= 100' failed.
Aborted
```

### 自定义断言处理

标准 `assert` 在失败时会调用 `abort()`，在嵌入式中这通常意味着直接复位。我们可以自定义处理方式：

```c
#include <stdint.h>

/* 自定义断言失败处理函数 */
void assert_failed(const char *file, uint32_t line) {
    /* 在嵌入式中：打印错误信息，然后停在这里等待调试器 */
    /* printf("Assert failed at %s:%lu\n", file, line); */
    (void)file;  /* 避免未使用警告 */
    (void)line;
    while (1) {
        /* 停在这里，等调试器连接 */
    }
}

/* 自定义 assert 宏 */
#define my_assert(expr) \
    do { \
        if (!(expr)) { \
            assert_failed(__FILE__, __LINE__); \
        } \
    } while (0)
```

**STM32 HAL 库的做法**：

STM32 HAL 库使用的就是这种模式：

```c
/* stm32f1xx_hal_conf.h 中可以定义 */
#define USE_FULL_ASSERT  1

#ifdef USE_FULL_ASSERT
  #define assert_param(expr) ((expr) ? (void)0 : assert_failed((uint8_t *)__FILE__, __LINE__))
#else
  #define assert_param(expr) ((void)0)
#endif
```

### 生产环境的断言策略

| 环境 | assert 行为 | 原因 |
|------|------------|------|
| 开发/调试 | 启用，失败时停机 | 尽早发现 bug |
| 测试 | 启用，失败时记录日志 | 收集测试覆盖率 |
| 生产 | 禁用或降级 | 避免停机影响用户 |

```c
/* 生产环境：禁用 assert（编译时消除） */
#define NDEBUG          /* 在 #include <assert.h> 之前定义 */
#include <assert.h>     /* assert 变成空操作 */

/* 或者：生产环境用更温和的处理 */
#ifdef PRODUCTION
  #define my_assert(expr) \
      do { \
          if (!(expr)) { \
              log_error(__FILE__, __LINE__); \
              return ERROR_INVALID_PARAM; \
          } \
      } while (0)
#else
  #define my_assert(expr) \
      do { \
          if (!(expr)) { \
              assert_failed(__FILE__, __LINE__); \
          } \
      } while (0)
#endif
```

---

## 2. GDB 调试——嵌入式开发者的利器

### GDB 是什么？

GDB（GNU Debugger）是 GNU 项目的调试器，支持源码级调试、断点、单步执行、查看变量和内存。在嵌入式开发中，GDB 通过远程调试协议连接硬件调试器（ST-Link、J-Link），实现对目标芯片的在线调试。

### GDB 基本命令速查

| 命令 | 缩写 | 作用 |
|------|------|------|
| `break main` | `b main` | 在 main 函数设断点 |
| `break file.c:42` | `b file.c:42` | 在指定文件第42行设断点 |
| `run` | `r` | 启动程序 |
| `continue` | `c` | 继续执行到下一个断点 |
| `next` | `n` | 单步执行（不进入函数） |
| `step` | `s` | 单步执行（进入函数） |
| `print var` | `p var` | 打印变量值 |
| `print *ptr` | `p *ptr` | 打印指针指向的值 |
| `print/x var` | `p/x var` | 以十六进制打印 |
| `info locals` | `i locals` | 查看所有局部变量 |
| `info registers` | `i reg` | 查看所有寄存器 |
| `backtrace` | `bt` | 查看调用栈 |
| `list` | `l` | 显示当前源码 |
| `watch var` | | 设置观察点（值变化时中断） |
| `x/16xb addr` | | 查看内存（16字节，十六进制） |
| `disassemble` | `disas` | 反汇编当前函数 |

### 远程调试连接

#### 使用 ST-Link

```bash
# 终端 1：启动 OpenOCD（ST-Link）
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg

# 终端 2：连接 GDB
arm-none-eabi-gdb your_program.elf
(gdb) target remote :3333
(gdb) monitor reset halt
(gdb) load
(gdb) break main
(gdb) continue
```

#### 使用 J-Link

```bash
# 终端 1：启动 J-Link GDB Server
JLinkGDBServer -device STM32F103C8 -if SWD -speed 4000

# 终端 2：连接 GDB
arm-none-eabi-gdb your_program.elf
(gdb) target remote :2331
(gdb) monitor reset
(gdb) load
(gdb) break main
(gdb) continue
```

### GDB 实战示例

```c
/* gdb-demo.c —— 用 GDB 调试这个程序 */
#include <stdint.h>

uint32_t calculate(uint32_t a, uint32_t b) {
    uint32_t sum = a + b;       /* GDB: p sum 查看值 */
    uint32_t product = a * b;   /* GDB: p product 查看值 */
    return sum + product;
}

int main(void) {
    uint32_t x = 3;             /* GDB: p x */
    uint32_t y = 4;             /* GDB: p y */
    uint32_t result = calculate(x, y);  /* GDB: s 进入函数 */
    /* GDB: p result → 应该是 3+4+3*4 = 19 */
    return 0;
}
```

**GDB 调试步骤**：
```bash
# 编译（带调试信息）
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -g gdb-demo.c -o gdb-demo.elf

# 启动 GDB
arm-none-eabi-gdb gdb-demo.elf

# 在 GDB 中
(gdb) break main          # 在 main 设断点
(gdb) run                 # 运行
(gdb) next                # 单步（跳过函数）
(gdb) step                # 单步（进入 calculate）
(gdb) print a             # 查看参数 a
(gdb) print b             # 查看参数 b
(gdb) print sum           # 查看局部变量 sum
(gdb) backtrace           # 查看调用栈
(gdb) info registers      # 查看寄存器状态
(gdb) continue            # 继续运行
```

### 查看寄存器和内存

```bash
# 查看所有寄存器
(gdb) info registers

# 查看特定寄存器
(gdb) print/x $pc         # 程序计数器
(gdb) print/x $sp         # 栈指针
(gdb) print/x $lr         # 链接寄存器

# 查看内存（STM32 外设寄存器）
(gdb) x/4xw 0x40013800    # USART1 基地址，4个32位字
(gdb) x/16xb 0x20000000   # SRAM 起始地址，16字节

# 反汇编当前函数
(gdb) disassemble
(gdb) disassemble /m       # 混合显示源码和汇编
```

---

## 3. 常见 Bug 排查

### 3.1 段错误（Segfault）

段错误发生在访问**非法内存地址**时。在嵌入式（Cortex-M）中，这通常表现为 HardFault。

**常见原因**：
- 访问 NULL 指针
- 访问未映射的内存区域
- 访问已释放的内存

```c
/* 段错误示例 */
void segfault_demo(void) {
    uint32_t *ptr = NULL;
    *ptr = 42;  /* 写入地址 0x00000000 → HardFault! */
}

/* 如何避免 */
void safe_write(uint32_t *ptr, uint32_t value) {
    if (ptr != NULL) {      /* 检查指针有效性 */
        *ptr = value;
    }
}
```

**调试方法**：
```bash
# GDB 中查看崩溃位置
(gdb) bt                    # 查看调用栈
(gdb) info registers        # 查看 PC（崩溃时的指令地址）
(gdb) print ptr             # 查看指针值，确认是 NULL
```

### 3.2 栈溢出

栈溢出发生在**栈空间用完**时。常见原因：
- 递归太深
- 局部数组太大
- 中断嵌套太深

```c
/* 栈溢出示例：无限递归 */
uint32_t factorial(uint32_t n) {
    if (n == 0) return 1;
    return n * factorial(n - 1);  /* n 太大时栈溢出 */
}

/* 栈溢出示例：局部数组太大 */
void big_array(void) {
    uint8_t buffer[8192];  /* 如果栈只有 1KB，这里就溢出了 */
    buffer[0] = 0xAA;
}
```

**栈溢出检测方法**：

```c
#include <stdint.h>

/* 方法 1：栈涂色（Stack Painting） */
#define STACK_PATTERN  0xDEADBEEF
#define STACK_SIZE     1024

static uint32_t stack_area[STACK_SIZE / 4];

void init_stack_canary(void) {
    /* 启动时用特殊值填充栈的底部区域 */
    for (uint32_t i = 0; i < 64; i++) {
        stack_area[i] = STACK_PATTERN;
    }
}

uint32_t check_stack_usage(void) {
    /* 从栈底向上扫描，找到第一个被覆盖的位置 */
    for (uint32_t i = 0; i < 64; i++) {
        if (stack_area[i] != STACK_PATTERN) {
            return (64 - i) * 4;  /* 已使用的字节数 */
        }
    }
    return 0;  /* 栈底未被触及 */
}

/* 方法 2：MSP 极限检查 */
extern uint32_t _estack;  /* 链接脚本定义的栈顶 */

uint32_t get_stack_usage(void) {
    uint32_t sp;
    __asm__ volatile ("mov %0, sp" : "=r"(sp));
    return (uint32_t)&_estack - sp;
}
```

### 3.3 硬故障（HardFault）

HardFault 是 Cortex-M 的硬件异常，发生在严重的总线错误或使用错误时。

**常见触发条件**：

| 条件 | 说明 |
|------|------|
| 访问未对齐地址 | 如 `*(uint32_t *)0x00000001` |
| 访问禁用区域 | 访问未使能的外设地址 |
| 执行未定义指令 | 跳转到数据区域执行 |
| 除零 | `x / 0` |
| 栈指针错误 | SP 指向非法地址 |

**HardFault Handler**：

```c
#include <stdint.h>

/* HardFault 处理函数 */
void HardFault_Handler(void) {
    /* 1. 保存故障信息（通过栈帧） */
    volatile uint32_t *sp;
    __asm__ volatile ("mov %0, sp" : "=r"(sp));

    /* 栈帧布局（Cortex-M 自动压栈）：
     * sp[0] = R0
     * sp[1] = R1
     * sp[2] = R2
     * sp[3] = R3
     * sp[4] = R12
     * sp[5] = LR (链接寄存器)
     * sp[6] = PC (程序计数器 —— 崩溃位置)
     * sp[7] = xPSR
     */
    volatile uint32_t r0  = sp[0];
    volatile uint32_t r1  = sp[1];
    volatile uint32_t lr  = sp[5];
    volatile uint32_t pc  = sp[6];  /* 崩溃时的 PC */
    volatile uint32_t xpsr = sp[7];

    (void)r0; (void)r1; (void)lr; (void)pc; (void)xpsr;

    /* 2. 读取故障状态寄存器 */
    volatile uint32_t cfsr  = *(volatile uint32_t *)0xE000ED28;  /* 可配置故障状态 */
    volatile uint32_t hfsr  = *(volatile uint32_t *)0xE000ED2C;  /* 硬故障状态 */
    volatile uint32_t mmfar = *(volatile uint32_t *)0xE000ED34;  /* 存储器管理故障地址 */
    volatile uint32_t bfar  = *(volatile uint32_t *)0xE000ED38;  /* 总线故障地址 */

    (void)cfsr; (void)hfsr; (void)mmfar; (void)bfar;

    /* 3. 停机等待调试器 */
    while (1) {
        /* 用 GDB 连接后查看 pc, cfsr, hfsr 的值 */
    }
}
```

**CFSR 位域解析**：

| 位 | 名称 | 含义 |
|----|------|------|
| [0] | IACCVIOL | 指令访问违规 |
| [1] | DACCVIOL | 数据访问违规 |
| [3] | MUNSTKERR | 出栈时错误 |
| [4] | MSTKERR | 入栈时错误 |
| [7] | MMARVALID | MMFAR 有效 |
| [8] | IBUSERR | 指令总线错误 |
| [9] | PRECISERR | 精确数据总线错误 |
| [10] | IMPRECISERR | 非精确数据总线错误 |
| [15] | BFARVALID | BFAR 有效 |
| [16] | UNDEFINSTR | 未定义指令 |
| [25] | DIVBYZERO | 除零 |

### 3.4 野指针

野指针是指**未初始化、已释放、或指向已失效作用域**的指针。

```c
/* 野指针场景 1：未初始化 */
void wild_ptr_1(void) {
    uint32_t *ptr;        /* 未初始化，值随机 */
    *ptr = 42;            /* 可能写入任意地址 */
}

/* 野指针场景 2：指向局部变量 */
uint32_t *get_ptr(void) {
    uint32_t local = 100;
    return &local;        /* local 在函数返回后失效！ */
}

/* 野指针场景 3：使用后置 NULL（仍可能被误用） */
void wild_ptr_3(void) {
    uint32_t *ptr = (uint32_t *)0x20001000;
    /* ... 使用 ptr ... */
    ptr = NULL;
    /* 如果其他地方保存了 ptr 的旧值，仍然是野指针 */
}
```

**预防措施**：

```c
/* 最佳实践 */
void safe_pointer_usage(void) {
    uint32_t *ptr = NULL;  /* 1. 声明时初始化为 NULL */

    ptr = allocate_buffer();
    if (ptr == NULL) {     /* 2. 使用前检查 */
        return;
    }

    /* ... 使用 ptr ... */

    free_buffer(ptr);
    ptr = NULL;            /* 3. 释放后置 NULL */
}
```

---

## 4. STM32 实际调试技巧

### 4.1 使用 UART 输出调试信息

在没有调试器时，UART printf 是最直接的调试手段：

```c
#include <stdint.h>

/* 重定向 printf 到 USART1（需要实现 _write） */
int _write(int fd, char *ptr, int len) {
    (void)fd;
    for (int i = 0; i < len; i++) {
        /* 等待发送完成 */
        while (!(*(volatile uint32_t *)0x40013800 & (1 << 7)));
        *(volatile uint32_t *)0x40013804 = (uint32_t)ptr[i];
    }
    return len;
}

/* 调试宏 */
#ifdef DEBUG
  #define DBG_PRINTF(...) printf(__VA_ARGS__)
#else
  #define DBG_PRINTF(...) ((void)0)
#endif

/* 使用示例 */
void process_sensor(void) {
    uint32_t value = read_adc();
    DBG_PRINTF("ADC value: %lu\r\n", value);

    if (value > 4095) {
        DBG_PRINTF("ERROR: ADC overflow!\r\n");
        return;
    }
}
```

### 4.2 使用 LED 指示调试状态

```c
#include <stdint.h>

/* LED 状态指示（PC13） */
#define GPIOC_ODR  (*(volatile uint32_t *)0x4001100C)

void debug_blink(uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        GPIOC_ODR &= ~(1 << 13);  /* LED 亮 */
        for (volatile uint32_t d = 0; d < 500000; d++);
        GPIOC_ODR |= (1 << 13);   /* LED 灭 */
        for (volatile uint32_t d = 0; d < 500000; d++);
    }
}

/* 在错误处理中使用 */
void error_handler(uint32_t error_code) {
    while (1) {
        debug_blink(error_code);   /* 闪烁次数 = 错误码 */
        for (volatile uint32_t d = 0; d < 2000000; d++);  /* 间隔 */
    }
}
```

---

## 5. 本章代码结构

```
07-debugging/
├── README.md              ← 你在这里
├── examples/
│   ├── assert-demo.c      ← 断言使用演示
│   ├── gdb-demo.c         ← GDB 调试示例代码
│   └── segfault-debug.c   ← 崩溃调试与 HardFault Handler
└── exercises/
    └── README.md          ← 练习题
```

### 编译验证

```bash
# 编译示例（带调试信息）
cd embedded-cpp-basics/07-debugging/examples

arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -g assert-demo.c -o assert-demo.elf
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -g gdb-demo.c -o gdb-demo.elf
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -g segfault-debug.c -o segfault-debug.elf

# 查看符号表
arm-none-eabi-nm assert-demo.elf

# 反汇编
arm-none-eabi-objdump -d -S gdb-demo.elf
```

---

## 6. 调试检查清单

遇到 bug 时，按以下顺序排查：

| 步骤 | 检查项 | 工具 |
|------|--------|------|
| 1 | 程序是否能正常编译？ | 编译器警告 (`-Wall -Wextra`) |
| 2 | 是否有 HardFault？ | LED 闪烁 / UART 输出 |
| 3 | 崩溃在哪条指令？ | GDB `bt` + `info reg` |
| 4 | 变量值是否正确？ | GDB `print` / UART printf |
| 5 | 栈是否溢出？ | 栈涂色检查 |
| 6 | 指针是否有效？ | 断言 + GDB `print ptr` |
| 7 | 中断是否干扰？ | 关中断测试 |
| 8 | 编译器优化是否影响？ | `-O0` vs `-O2` 对比 |

---

## 7. 知识检查清单

学完本章，你应该能回答：

- [ ] `assert` 的作用是什么？什么时候应该使用？
- [ ] 如何自定义断言失败的处理函数？
- [ ] 生产环境中 `assert` 应该如何处理？
- [ ] 如何使用 GDB 设置断点、单步执行、查看变量？
- [ ] ST-Link 和 J-Link 的 GDB 连接方式有什么区别？
- [ ] Cortex-M 的 HardFault 是什么？如何查看崩溃位置？
- [ ] CFSR 寄存器的各个位域代表什么含义？
- [ ] 什么是栈溢出？如何检测？
- [ ] 什么是野指针？如何预防？
- [ ] 如何通过 UART printf 调试嵌入式程序？

---

## 参考资料

- [GDB 官方文档](https://sourceware.org/gdb/documentation/)
- [ARM Cortex-M3 Technical Reference Manual — Exception Model](https://developer.arm.com/documentation/ddi0337/latest)
- [STM32 HardFault 调试指南](https://www.st.com/resource/en/application_note/an4737-stm32f7-system-architecture-stmicroelectronics.pdf)
- [OpenOCD 官方文档](http://openocd.org/doc/html/index.html)

---

**上一章**：[第06章 · 编译器优化](../06-compiler-optimization/) —— 理解编译器优化行为，避免优化导致的 bug。

**下一章**：[第08章 · 原子操作与内存屏障](../08-atomic-memory-barriers/) —— 理解原子操作、内存屏障，确保多线程/中断环境下的代码正确性。
