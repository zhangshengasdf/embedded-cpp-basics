# 第04章 · 内存模型

> **目标**: 理解STM32内存映射、栈(Stack)与堆(Heap)的工作原理，掌握嵌入式系统的内存管理基础。
>
> **前置知识**: [第03章 · 位操作与位域](../03-bit-operations/)
>
> **本章要点**:
> - STM32内存映射（Flash / SRAM / 外设 / Bitband）
> - 栈的生长方向、栈帧结构、栈溢出检测
> - 堆的内存分配、malloc风险、内存碎片
> - 静态分配 vs 动态分配的选择

---

## TL;DR

```text
┌──────────────────────────────────────────────────────────────┐
│                    STM32 内存模型速览                         │
├──────────────────────────────────────────────────────────────┤
│  0x0800_0000  Flash (代码 + 常量)                            │
│  0x2000_0000  SRAM  (变量 + 栈 + 堆)                        │
│  0x4000_0000  外设寄存器 (GPIO/UART/I2C)                    │
│  0x4200_0000  Bitband区域 (原子位操作)                      │
├──────────────────────────────────────────────────────────────┤
│  栈: 高→低生长, 编译器管理, 自动分配/释放                    │
│  堆: 低→高生长, 程序员管理, 需手动malloc/free                 │
│  规则: 嵌入式优先静态分配, 避免动态分配                       │
└──────────────────────────────────────────────────────────────┘
```

---

## 1. STM32 内存映射

STM32的4GB地址空间按功能划分为多个区域：

| 区域 | 起始地址 | 用途 | 特性 |
|------|----------|------|------|
| Flash | 0x0800_0000 | 代码、常量 | 掉电保持，读快写慢 |
| SRAM | 0x2000_0000 | 变量、栈、堆 | 读写快，掉电丢失 |
| 外设 | 0x4000_0000 | GPIO/UART等 | 寄存器映射到地址空间 |
| Bitband | 0x4200_0000 | 原子位操作 | 1位映射到1个32位字 |

### 1.1 Flash 区域 (0x08000000)

Flash存储以下内容：
- **代码段** (.text): 编译后的机器指令
- **只读数据段** (.rodata): const变量、字符串常量
- **初始化数据的初始值** (.data的LMA副本)

```c
const uint32_t version = 0x0100;     // 存在Flash的.rodata段
const char msg[] = "Hello STM32";    // 存在Flash的.rodata段
```

### 1.2 SRAM 区域 (0x20000000)

SRAM存储以下内容：
- **已初始化数据段** (.data): 有初始值的全局/静态变量
- **未初始化数据段** (.bss): 无初始值的全局/静态变量（启动时清零）
- **堆** (heap): malloc分配的内存
- **栈** (stack): 局部变量、函数参数、返回地址

```c
uint32_t global_init = 42;    // .data段 (SRAM)
uint32_t global_bss;           // .bss段  (SRAM, 启动时清零)
static uint32_t static_var;    // .bss段  (SRAM, 启动时清零)
```

### 1.3 外设区域 (0x40000000)

外设寄存器映射到固定地址，通过指针访问：

```c
// GPIOC的输出数据寄存器 (ODR) 地址
#define GPIOC_ODR  (*(volatile uint32_t*)0x4001100C)

GPIOC_ODR |= (1 << 13);  // 设置PC13
```

### 1.4 Bitband 区域 (0x42000000)

Bitband将SRAM的每个位映射到一个32位字，实现原子操作：

```c
// 计算Bitband地址的宏
#define BITBAND_SRAM(addr, bit) \
    ((volatile uint32_t*)(0x22000000 + \
     ((uint32_t)(addr) - 0x20000000) * 32 + (bit) * 4))

// 原子设置SRAM中的某一位
uint32_t flags = 0;
*BITBAND_SRAM(&flags, 3) = 1;  // 原子设置bit3, 不影响其他位
```

---

## 2. 栈 (Stack)

### 2.1 栈的基本概念

栈是用于存储局部变量、函数参数和返回地址的内存区域。

```
ARM Cortex-M 栈的生长方向: 高地址 → 低地址

高地址 ┌─────────────────┐ ← 栈底 (栈起始地址, 由链接脚本定义)
       │   main的局部变量  │
       │   main的返回地址  │
       ├─────────────────┤
       │  func_a局部变量   │
       │  func_a返回地址   │
       ├─────────────────┤
       │  func_b局部变量   │  ← 栈顶 (SP寄存器指向这里)
       ├─────────────────┤
       │                  │
       │   未使用的栈空间   │
       │                  │
低地址 └─────────────────┘
```

### 2.2 栈帧结构

每次函数调用都会在栈上创建一个**栈帧** (Stack Frame)：

```c
void func_b(int x) {
    int local = x * 2;     // 栈帧中的局部变量
    // ...
}

void func_a(int n) {
    int arr[4];            // 栈帧中的局部数组
    func_b(n);             // 调用func_b, 压入新栈帧
    // func_b返回, 弹出栈帧
}
```

### 2.3 栈溢出检测

栈空间是有限的，超出会导致**栈溢出**，破坏相邻数据：

```c
// 危险: 递归过深或局部数组过大
void dangerous_func(int depth) {
    uint8_t buffer[1024];  // 每次调用消耗1KB栈空间
    if (depth < 100) {
        dangerous_func(depth + 1);  // 100层 = 100KB, 可能溢出!
    }
}
```

**栈溢出检测方法**：

1. **栈保护字 (Stack Canary)**: 在栈底放置哨兵值，定期检查是否被覆盖
2. **MPU保护**: 用内存保护单元在栈底部设置不可访问区域
3. **栈使用统计**: 编译时估算，运行时填充特殊模式 (如0xDEADBEEF)

```c
// 填充栈空间用于检测使用率
#define STACK_FILL_PATTERN 0xDEADBEEF

void fill_stack(uint32_t *stack_bottom, size_t words) {
    for (size_t i = 0; i < words; i++) {
        stack_bottom[i] = STACK_FILL_PATTERN;
    }
}

// 检查栈高水位
size_t check_stack_usage(uint32_t *stack_bottom, size_t words) {
    size_t unused = 0;
    for (size_t i = 0; i < words; i++) {
        if (stack_bottom[i] == STACK_FILL_PATTERN) {
            unused++;
        } else {
            break;
        }
    }
    return words - unused;  // 已使用的栈字数
}
```

---

## 3. 堆 (Heap)

### 3.1 堆的基本概念

堆用于动态内存分配，由程序员手动管理：

```c
#include <stdlib.h>

void example(void) {
    // 在堆上分配100字节
    uint8_t *buf = (uint8_t*)malloc(100);
    if (buf == NULL) {
        // 分配失败处理
        return;
    }

    // 使用内存...
    buf[0] = 0xAA;

    // 必须手动释放
    free(buf);
    buf = NULL;  // 防止悬空指针
}
```

### 3.2 malloc 在嵌入式中的风险

| 风险 | 说明 | 后果 |
|------|------|------|
| 分配失败 | 内存不足返回NULL | 空指针访问崩溃 |
| 内存泄漏 | 忘记free | 内存逐渐耗尽 |
| 碎片化 | 频繁分配/释放 | 有足够总空间但无法分配连续块 |
| 不确定性 | 分配时间不可预测 | 实时系统中可能导致时序问题 |
| 线程安全 | 多线程需加锁 | 增加开销和复杂性 |

### 3.3 内存碎片问题

```
初始状态: [████████████████████] (连续空闲空间)

分配后:   [A][B][C][D][E][F][G][H] (全部分配)

释放偶数: [  ][B][  ][D][  ][F][  ][H] (产生碎片)

尝试分配200字节连续块 → 失败!
(虽然总空闲空间足够, 但不连续)
```

### 3.4 静态分配 vs 动态分配

| 特性 | 静态分配 | 动态分配 |
|------|----------|----------|
| 时机 | 编译时确定 | 运行时决定 |
| 位置 | .data/.bss段 | 堆 |
| 管理 | 自动 (编译器) | 手动 (程序员) |
| 速度 | 极快 (无分配开销) | 较慢 (需查找空闲块) |
| 碎片 | 无 | 有 |
| 适用 | 大小已知、生命周期长 | 大小运行时确定 |

**嵌入式最佳实践**: 优先使用静态分配，避免运行时不确定性。

---

## 4. 代码示例

本章包含以下示例：

| 文件 | 内容 | 运行环境 |
|------|------|----------|
| [examples/memory-map.c](examples/memory-map.c) | 变量在不同段中的分布 | 主机/STM32 |
| [examples/stack-demo.c](examples/stack-demo.c) | 栈增长与溢出检测 | 主机/STM32 |
| [examples/heap-demo.c](examples/heap-demo.c) | 堆分配与碎片演示 | 主机/STM32 |
| [examples/linker-script.md](examples/linker-script.md) | 链接脚本详解 | 文档 |

### 编译运行（主机环境）

```bash
# 编译并运行内存映射示例
gcc -std=c99 -Wall -Wextra -o memory-map examples/memory-map.c && ./memory-map

# 编译并运行栈演示
gcc -std=c99 -Wall -Wextra -o stack-demo examples/stack-demo.c && ./stack-demo

# 编译并运行堆演示
gcc -std=c99 -Wall -Wextra -o heap-demo examples/heap-demo.c && ./heap-demo
```

### 编译运行（STM32目标）

```bash
# 交叉编译（需要arm-none-eabi-gcc）
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -Wall -Os \
    -T linker.ld startup_stm32f103.s examples/memory-map.c \
    -o build/memory-map.elf

# 查看段信息
arm-none-eabi-size build/memory-map.elf
arm-none-eabi-objdump -h build/memory-map.elf
```

---

## 5. STM32 应用

### 5.1 查看内存使用

使用 `arm-none-eabi-size` 查看固件的Flash和SRAM使用情况：

```bash
$ arm-none-eabi-size firmware.elf
   text    data     bss     dec     hex filename
   8192     128    2048   10368    2880 firmware.elf

# text  = Flash使用 (.text + .rodata)
# data  = Flash中.data的初始值 + SRAM中.data
# bss   = SRAM中.bss (清零区域)
```

### 5.2 栈大小规划

STM32项目中栈大小在启动文件或链接脚本中定义：

```ld
/* 链接脚本中定义栈大小 */
_Min_Heap_Size  = 0x200;   /* 512字节堆 */
_Min_Stack_Size = 0x400;   /* 1024字节栈 */
```

**栈大小估算**：
- 统计所有函数的局部变量大小
- 考虑最深调用路径
- 预留20-30%安全余量

### 5.3 避免堆分配的技巧

```c
// 不推荐: 运行时动态分配
void process_data(size_t len) {
    uint8_t *buf = malloc(len);  // 嵌入式中应避免
    // ...
    free(buf);
}

// 推荐: 预分配静态缓冲区
#define MAX_DATA_LEN 256
static uint8_t buf[MAX_DATA_LEN];  // 编译时分配

void process_data(size_t len) {
    if (len > MAX_DATA_LEN) {
        return;  // 参数检查
    }
    // 使用buf...
}
```

---

## 6. 练习

详见 [exercises/README.md](exercises/README.md)

---

## 7. 本章知识检查清单

完成本章后，你应该能够：

- [ ] 说出STM32四个主要内存区域及其地址范围
- [ ] 解释变量如何分配到 .data、.bss、.rodata 段
- [ ] 描述ARM Cortex-M栈的生长方向
- [ ] 说明栈帧包含哪些内容
- [ ] 列出栈溢出的检测方法
- [ ] 解释malloc在嵌入式中的风险
- [ ] 描述内存碎片的产生原因
- [ ] 对比静态分配与动态分配的优缺点
- [ ] 阅读简单的链接脚本并理解其含义
- [ ] 使用 `arm-none-eabi-size` 分析固件内存使用

---

## 下一步

→ [第05章 · 链接过程与启动文件](../05-linker-startup/)
