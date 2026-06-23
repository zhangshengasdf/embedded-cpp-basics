# 第05章 · 链接过程与启动文件

> **目标**: 理解链接脚本的结构与作用，掌握启动文件的执行流程，搞清楚从上电到 `main()` 之间到底发生了什么。
>
> **前置知识**: 第04章（内存模型 — Flash/SRAM/栈/堆）
>
> **本章难度**: ★★★★☆（偏底层，需要结合汇编理解）

---

## TL;DR

> **链接脚本（Linker Script）** 告诉链接器：代码和数据放在内存的什么位置。
>
> **启动文件（Startup File）** 告诉 CPU：上电后第一步做什么。
>
> **核心流程**: 上电 → 读向量表 → Reset_Handler → 拷贝 `.data` → 清零 `.bss` → SystemInit → main()
>
> **关键符号**: `_sdata`, `_edata`, `_sbss`, `_ebss`, `_stack_top`, `_ldata`

---

## 1. 为什么需要了解链接脚本和启动文件？

在嵌入式开发中，你写的 C 代码并不是直接就能在 MCU 上运行的。从源码到运行，中间有两个关键角色：

- **链接脚本**: 决定"东西放哪里" — 代码放 Flash 哪个区域？变量放 RAM 哪个区域？
- **启动文件**: 决定"上电干什么" — 先设置栈指针，再初始化变量，最后跳到 main()

如果你不理解这两个文件，以下问题你将无法回答：

- 为什么全局变量上电后就有初始值？谁帮我搬的？
- 为什么栈溢出不会报错而是覆盖其他变量？
- 向量表到底是什么？中断是怎么跳转的？
- `.data` 段和 `.bss` 段有什么区别？

---

## 2. 链接脚本（Linker Script）

### 2.1 什么是链接脚本？

链接脚本是一个 `.ld` 文件，它传递给链接器（`ld` / `arm-none-eabi-ld`），用来描述：

1. **MEMORY**: 芯片有哪些内存区域，各在哪里，各有多大
2. **SECTIONS**: 各种段（代码、数据、BSS等）分别放在哪个内存区域
3. **符号**: 定义一些地址标签，供启动文件或 C 代码使用

### 2.2 MEMORY 命令

```ld
MEMORY {
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 64K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}
```

- `FLASH (rx)`: Flash 区域，可读（r）、可执行（x），起始地址 `0x08000000`，大小 64KB
- `RAM (rwx)`: RAM 区域，可读、可写、可执行，起始地址 `0x20000000`，大小 20KB
- 起始地址和大小来自芯片的数据手册（Reference Manual）

> **注意**: 这里的属性标记 `(rx)`, `(rwx)` 是给链接器的提示，不是硬件强制的。硬件的 MPU（内存保护单元）才是真正执行权限控制的。

### 2.3 SECTIONS 命令

```ld
SECTIONS {
    /* 代码段 — 放在 Flash */
    .text : {
        *(.vectors)    /* 向量表放在最前面 */
        *(.text*)      /* 所有代码 */
        *(.rodata*)    /* 只读数据（const 变量） */
    } > FLASH

    /* 已初始化数据段 — 运行在 RAM，存储在 Flash */
    .data : {
        _sdata = .;         /* 标记 .data 段起始地址 */
        *(.data*)
        _edata = .;         /* 标记 .data 段结束地址 */
    } > RAM AT > FLASH

    /* 未初始化数据段 — 运行在 RAM */
    .bss : {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        _ebss = .;
    } > RAM
}
```

#### 段的含义

| 段名 | 内容 | 存储位置 | 运行位置 | 初始化 |
|------|------|----------|----------|--------|
| `.text` | 代码 + 只读数据 | Flash | Flash | 不需要 |
| `.data` | 已初始化全局变量 | Flash | RAM | 启动时从 Flash 拷贝到 RAM |
| `.bss` | 未初始化全局变量 | 不占 Flash | RAM | 启动时清零 |

#### `> RAM AT > FLASH` 是什么意思？

`.data` 段的运行地址（VMA）在 RAM，但加载地址（LMA）在 Flash。

- **VMA（Virtual Memory Address）**: 程序运行时访问的地址 — RAM
- **LMA（Load Memory Address）**: 程序烧录时存放的地址 — Flash

这是必须的，因为：
- RAM 掉电后数据丢失，所以初始值必须保存在 Flash 中
- 上电后，启动代码负责把 Flash 中的初始值拷贝到 RAM

### 2.4 符号定义

```ld
_sdata = .;    /* 当前地址赋值给 _sdata 符号 */
_edata = .;    /* 当前地址赋值给 _edata 符号 */
```

- `.` 是"当前位置计数器"（location counter），代表当前地址
- 这些符号会被启动文件的汇编代码引用，用来确定拷贝/清零的范围

在 C 代码中也可以使用：

```c
extern uint32_t _sdata;
extern uint32_t _edata;

size_t data_size = (uint8_t *)&_edata - (uint8_t *)&_sdata;
```

### 2.5 栈指针的定义

栈指针通常定义在链接脚本的最前面或单独定义：

```ld
/* 栈的大小 */
_Min_Heap_Size  = 0x200;   /* 512 字节堆 */
_Min_Stack_Size = 0x400;   /* 1024 字节栈 */

/* 栈向高地址增长，所以栈顶在 RAM 的末尾 */
_estack = ORIGIN(RAM) + LENGTH(RAM);
```

---

## 3. 启动文件（Startup File）

### 3.1 启动文件是什么？

启动文件是一个汇编文件（`.s`），它是 MCU 上电后执行的**第一段代码**。

它的职责：
1. 定义向量表（中断入口地址表）
2. 实现 `Reset_Handler`（复位处理函数）
3. 初始化 `.data` 段和 `.bss` 段
4. 调用系统初始化函数 `SystemInit`
5. 跳转到 `main()`

### 3.2 向量表（Vector Table）

向量表是一个**地址数组**，放在 Flash 的最前面（地址 `0x08000000`）。

```
地址            内容
0x08000000      _stack_top        ← 初始栈指针 (MSP)
0x08000004      Reset_Handler     ← 复位处理函数地址
0x08000008      NMI_Handler       ← NMI 中断入口
0x0800000C      HardFault_Handler ← 硬件错误入口
0x08000010      MemManage_Handler ← 内存保护错误
...             ...
```

ARM Cortex-M 内核的设计：
- 上电后，CPU 从地址 `0x08000000` 读取栈指针值，加载到 MSP（Main Stack Pointer）
- 然后从地址 `0x08000004` 读取复位处理函数地址，跳转执行

### 3.3 Reset_Handler 流程

```
Reset_Handler
    │
    ├── 1. 拷贝 .data 段（Flash → RAM）
    │      源地址: _ldata（Flash 中 .data 的加载地址）
    │      目标地址: _sdata ~ _edata（RAM 中的运行地址）
    │
    ├── 2. 清零 .bss 段
    │      范围: _sbss ~ _ebss
    │
    ├── 3. 调用 SystemInit()
    │      配置时钟、Flash 等待周期等
    │
    └── 4. 跳转到 main()
           从此进入你的 C 代码世界
```

### 3.4 详细步骤

#### 步骤 1: 拷贝 .data 段

```assembly
ldr r0, =_sdata      /* r0 = .data 段在 RAM 中的起始地址 */
ldr r1, =_edata      /* r1 = .data 段在 RAM 中的结束地址 */
ldr r2, =_ldata      /* r2 = .data 段在 Flash 中的起始地址 */
copy_loop:
    cmp r0, r1        /* 拷贝完了吗？ */
    bge copy_done     /* 如果 r0 >= r1，结束 */
    ldr r3, [r2], #4  /* 从 Flash 读 4 字节，r2 += 4 */
    str r3, [r0], #4  /* 写入 RAM，r0 += 4 */
    b copy_loop
copy_done:
```

#### 步骤 2: 清零 .bss 段

```assembly
ldr r0, =_sbss       /* r0 = .bss 段起始地址 */
ldr r1, =_ebss       /* r1 = .bss 段结束地址 */
mov r2, #0           /* r2 = 0 */
zero_loop:
    cmp r0, r1
    bge zero_done
    str r2, [r0], #4  /* 写入 0，r0 += 4 */
    b zero_loop
zero_done:
```

#### 步骤 3: 调用 SystemInit

```assembly
bl SystemInit         /* 调用系统初始化（时钟配置等） */
```

`SystemInit` 通常由芯片厂商提供（如 STM32 的 `system_stm32f4xx.c`），主要工作：
- 配置 Flash 等待周期
- 配置时钟树（HSE → PLL → SYSCLK）
- 配置总线时钟分频

#### 步骤 4: 跳转到 main

```assembly
bl main               /* 跳转到 main 函数 */
                      /* 如果 main 返回，不应该到这里 */
bx lr                 /* 理论上不会执行 */
```

### 3.5 .weak 指令

```assembly
.weak SystemInit
SystemInit:
    bx lr             /* 默认实现：直接返回 */
```

- `.weak` 声明一个"弱符号"
- 如果用户在 C 代码中定义了 `SystemInit`，链接器会使用用户的版本
- 如果用户没有定义，就使用启动文件中的默认版本（空函数）
- 这个机制让用户可以**可选地**覆盖默认行为

---

## 4. 完整的启动流程图

```
┌─────────────────────────────────────────────────────────┐
│                    MCU 上电 / 复位                        │
└────────────────────────┬────────────────────────────────┘
                         │
                         ▼
┌─────────────────────────────────────────────────────────┐
│  Cortex-M 硬件行为:                                      │
│  1. 从 0x08000000 读取 _stack_top → MSP (主栈指针)       │
│  2. 从 0x08000004 读取 Reset_Handler 地址 → PC           │
└────────────────────────┬────────────────────────────────┘
                         │
                         ▼
┌─────────────────────────────────────────────────────────┐
│  Reset_Handler:                                         │
│  1. 拷贝 .data 段: Flash → RAM                          │
│  2. 清零 .bss 段: RAM 中清零                             │
│  3. bl SystemInit: 配置时钟                              │
│  4. bl main: 进入用户代码                                 │
└─────────────────────────────────────────────────────────┘
```

---

## 5. STM32 实际应用

### 5.1 STM32 的链接脚本

STM32CubeMX 生成的链接脚本（如 `STM32F407VGTx_FLASH.ld`）比最小示例复杂很多，但核心结构是一样的：

```ld
/* 典型 STM32F407 链接脚本片段 */
MEMORY {
    RAM    (xrw) : ORIGIN = 0x20000000, LENGTH = 128K
    CCMRAM (rw)  : ORIGIN = 0x10000000, LENGTH = 64K
    FLASH  (rx)  : ORIGIN = 0x08000000, LENGTH = 1024K
}
```

注意 CCMRAM（Core Coupled Memory）：
- 只能被 CPU 核心直接访问，DMA 无法访问
- 适合存放频繁访问的变量或栈

### 5.2 STM32 的启动文件

STM32CubeMX 生成的启动文件（如 `startup_stm32f407xx.s`）包含：

- 完整的向量表（所有中断入口，约 100+ 个）
- `Reset_Handler` 实现
- 默认的中断处理函数（全部 `.weak` 指向 `Default_Handler`）

```assembly
/* STM32 向量表片段 */
.word _estack             /* 栈顶地址 */
.word Reset_Handler       /* Reset */
.word NMI_Handler         /* NMI */
.word HardFault_Handler   /* Hard Fault */
.word MemManage_Handler   /* MPU Fault */
.word BusFault_Handler    /* Bus Fault */
.word UsageFault_Handler  /* Usage Fault */
.word 0                   /* Reserved */
.word 0                   /* Reserved */
.word 0                   /* Reserved */
.word 0                   /* Reserved */
.word SVC_Handler         /* SVCall */
.word DebugMon_Handler    /* Debug Monitor */
.word 0                   /* Reserved */
.word PendSV_Handler      /* PendSV */
.word SysTick_Handler     /* SysTick */
/* ... 外设中断 ... */
.word USART1_IRQHandler
.word USART2_IRQHandler
/* ... */
```

### 5.3 实际项目中的注意事项

1. **不要修改启动文件**: STM32CubeMX 重新生成代码时会覆盖你的修改
2. **通过 `.weak` 机制覆盖**: 在 C 代码中定义同名函数即可覆盖默认实现
3. **栈大小需要调整**: 默认的栈大小（通常 0x400 = 1KB）可能不够，需要根据实际使用调整
4. **堆大小同理**: 如果使用 `malloc`，需要在链接脚本中配置堆大小

---

## 6. 代码示例

本章的 `examples/` 目录包含：

| 文件 | 说明 |
|------|------|
| `minimal.ld` | 最小链接脚本示例，带详细注释 |
| `simple-startup.s` | 简化版启动文件，展示核心流程 |
| `startup-annotated.md` | 启动文件逐行注释解析 |

---

## 7. 关键概念总结

| 概念 | 说明 |
|------|------|
| 链接脚本 (`.ld`) | 告诉链接器代码和数据放在哪里 |
| MEMORY 命令 | 定义芯片的内存区域 |
| SECTIONS 命令 | 定义各段的布局和存放位置 |
| VMA / LMA | 运行地址 vs 加载地址（.data 段的两个地址） |
| 启动文件 (`.s`) | 上电后执行的第一段汇编代码 |
| 向量表 | 中断入口地址数组，放在 Flash 最前面 |
| Reset_Handler | 复位处理函数，负责初始化后跳转到 main |
| .data 段 | 已初始化全局变量（Flash 存储，RAM 运行） |
| .bss 段 | 未初始化全局变量（RAM，启动时清零） |
| .weak 符号 | 弱符号，可被用户代码覆盖 |

---

## 8. 自检清单

完成本章后，你应该能够回答以下问题：

- [ ] 链接脚本中 `MEMORY` 和 `SECTIONS` 的作用是什么？
- [ ] `.data` 段的 VMA 和 LMA 分别在哪里？为什么要分开？
- [ ] `.data` 段和 `.bss` 段有什么区别？
- [ ] `_sdata`, `_edata`, `_sbss`, `_ebss` 这些符号是谁定义的？谁使用？
- [ ] 向量表放在 Flash 的什么位置？为什么？
- [ ] Reset_Handler 的四个步骤分别做什么？
- [ ] `.weak` 指令的作用是什么？`SystemInit` 为什么用 `.weak`？
- [ ] Cortex-M 上电后，CPU 是怎么知道栈指针和第一条指令地址的？
- [ ] 为什么栈向高地址增长，栈顶在 RAM 末尾？
- [ ] 如何在 C 代码中使用链接脚本定义的符号？

---

## 9. 练习

详见 [exercises/README.md](exercises/README.md)。

---

## 10. 延伸阅读

- [ARM Cortex-M Technical Reference Manual](https://developer.arm.com/documentation/) — 向量表和启动机制的权威文档
- [GNU LD Manual](https://sourceware.org/binutils/docs/ld/) — 链接脚本完整参考
- [STM32 Reference Manual](https://www.st.com/) — 具体芯片的内存映射

---

**下一章**: [第06章 · 编译器优化](../06-compiler-optimization/) — 了解编译器如何优化你的代码，以及如何控制优化行为。
