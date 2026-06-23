# 第05章 练习

> 本章练习帮助你掌握链接脚本和启动文件的核心概念。

---

## 基础练习

### 练习 1: 读懂链接脚本

**任务**: 阅读以下链接脚本，回答问题。

```ld
MEMORY {
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 128K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}

SECTIONS {
    .text : {
        *(.vectors)
        *(.text*)
        *(.rodata*)
    } > FLASH

    .data : {
        _sdata = .;
        *(.data*)
        _edata = .;
    } > RAM AT > FLASH

    .bss : {
        _sbss = .;
        *(.bss*)
        _ebss = .;
    } > RAM

    _estack = ORIGIN(RAM) + LENGTH(RAM);
}
```

**问题**:
1. Flash 的起始地址是多少？大小是多少？
2. `_estack` 的值是多少？（用十六进制表示）
3. `.data` 段的 VMA 在哪里？LMA 在哪里？
4. `.bss` 段需要占用 Flash 空间吗？为什么？

**提示**: 查看 MEMORY 命令的定义，计算 ORIGIN + LENGTH。

<details>
<summary>参考答案</summary>

1. Flash 起始地址 `0x08000000`，大小 128KB
2. `_estack = 0x20000000 + 0x10000 = 0x20010000`
3. VMA 在 RAM（`0x20000000`），LMA 在 FLASH（`0x08000000`）
4. 不需要。`.bss` 段全是零，只需要在 RAM 中清零，不占用 Flash 空间

</details>

---

### 练习 2: 理解启动顺序

**任务**: 将以下启动步骤按正确顺序排列。

```
A. 跳转到 main()
B. 拷贝 .data 段
C. Cortex-M 读取向量表
D. 调用 SystemInit
E. 清零 .bss 段
F. 加载栈指针到 MSP
```

**提示**: 回忆本章的启动流程图。

<details>
<summary>参考答案</summary>

正确顺序: **F → C → B → E → D → A**

1. **F**: Cortex-M 硬件自动从 0x08000000 读取栈指针值到 MSP
2. **C**: 从 0x08000004 读取 Reset_Handler 地址（向量表第二项）
3. **B**: Reset_Handler 开始执行，先拷贝 .data 段
4. **E**: 清零 .bss 段
5. **D**: 调用 SystemInit 配置时钟
6. **A**: 跳转到 main()

注意: F 和 C 是硬件自动完成的，不需要软件参与。B~A 是 Reset_Handler 中的代码。

</details>

---

### 练习 3: .data 和 .bss 的区别

**任务**: 给出以下变量会进入哪个段，并说明原因。

```c
int global_init = 42;        /* 变量 1 */
int global_uninit;           /* 变量 2 */
static int static_init = 10; /* 变量 3 */
static int static_uninit;    /* 变量 4 */
const int readonly = 100;    /* 变量 5 */
```

**提示**: 已初始化非零 → .data，未初始化 → .bss，const → .rodata。

<details>
<summary>参考答案</summary>

| 变量 | 段 | 原因 |
|------|-----|------|
| `global_init = 42` | `.data` | 已初始化，初始值非零 |
| `global_uninit` | `.bss` | 未初始化，C 保证初始值为 0 |
| `static_init = 10` | `.data` | 静态变量，已初始化，初始值非零 |
| `static_uninit` | `.bss` | 静态变量，未初始化 |
| `readonly = 100` | `.rodata` | const 变量，放在只读数据段 |

关键区别:
- `.data` 需要占用 Flash（存储初始值），启动时拷贝到 RAM
- `.bss` 不占用 Flash（只需要清零），节省空间
- `.rodata` 留在 Flash 中，不拷贝到 RAM

</details>

---

### 练习 4: 向量表分析

**任务**: 观察以下向量表，回答问题。

```asm
__Vectors:
    .word _stack_top         /* 偏移 0x00 */
    .word Reset_Handler      /* 偏移 0x04 */
    .word NMI_Handler        /* 偏移 0x08 */
    .word HardFault_Handler  /* 偏移 0x0C */
    .word MemManage_Handler  /* 偏移 0x10 */
    .word BusFault_Handler   /* 偏移 0x14 */
    .word UsageFault_Handler /* 偏移 0x18 */
```

**问题**:
1. 如果 Flash 起始地址是 0x08000000，`NMI_Handler` 的地址存放在哪个物理地址？
2. Cortex-M 是怎么知道栈顶地址的？
3. 为什么向量表必须放在 Flash 的最前面？

**提示**: 偏移量 + 基地址 = 物理地址。

<details>
<summary>参考答案</1. `0x08000000 + 0x08 = 0x08000008` — NMI_Handler 的地址存放在 0x08000008
2. Cortex-M 硬件自动从地址 0x08000000 读取第一个 .word 的值（即 `_stack_top`），加载到 MSP 寄存器
3. 因为 ARM Cortex-M 的硬件设计规定：上电后从固定的地址（0x08000000）开始读取向量表。这是芯片设计决定的，不可更改。

</details>

---

### 练习 5: .weak 符号

**任务**: 以下代码中，最终 `SystemInit` 会执行哪个版本？

```c
/* 文件: main.c */
void SystemInit(void) {
    /* 配置时钟为 168MHz */
    RCC->PLLCFGR = ...;
}
```

```asm
/* 文件: startup.s */
    .weak SystemInit
SystemInit:
    bx lr           /* 默认空实现 */
```

**问题**:
1. 如果 `main.c` 和 `startup.s` 都参与链接，最终执行哪个 `SystemInit`？
2. 如果只有 `startup.s` 参与链接（没有 main.c），执行哪个？
3. `.weak` 和 `.global` 同时存在时，链接器如何选择？

**提示**: 强符号优先于弱符号。

<details>
<summary>参考答案</summary>

1. 执行 `main.c` 中的版本。因为 `main.c` 中的 `SystemInit` 是强符号（默认就是 .global），而 `startup.s` 中是弱符号（.weak）。**强符号优先**。

2. 执行 `startup.s` 中的默认版本（直接返回）。因为没有强符号覆盖。

3. 链接规则:
   - 只有强符号 → 使用强符号
   - 只有弱符号 → 使用弱符号
   - 强 + 弱 → 使用强符号
   - 多个强符号 → 链接错误（重复定义）

这个机制让用户可以**可选地**覆盖默认行为。如果不需要自定义，就不定义；如果需要，直接定义同名函数即可。

</details>

---

## 进阶练习

### 练习 6: 自定义链接脚本段

**任务**: 在链接脚本中添加一个自定义段 `.fast_code`，要求：
- 放在 RAM 中（因为 RAM 访问比 Flash 快）
- 放在 CCMRAM 中（如果芯片有的话）
- 定义 `_sfast` 和 `_efast` 符号标记段的起止地址

**提示**: 参考 `.data` 段的定义方式。

<details>
<summary>参考答案</summary>

```ld
MEMORY {
    FLASH  (rx)  : ORIGIN = 0x08000000, LENGTH = 1024K
    RAM    (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
    CCMRAM (rw)  : ORIGIN = 0x10000000, LENGTH = 64K
}

SECTIONS {
    /* ... 其他段 ... */

    /* 快速代码段 — 放在 CCMRAM 中 */
    _sfast = ADDR(.fast_code);

    .fast_code : {
        . = ALIGN(4);
        *(.fast_code*)
        . = ALIGN(4);
        _efast = .;
    } > CCMRAM AT > FLASH

    _lfast = LOADADDR(.fast_code);
}
```

在 C 代码中使用:

```c
/* 将函数放入 .fast_code 段 */
__attribute__((section(".fast_code")))
void fast_function(void) {
    /* 时间关键的代码 */
}
```

注意: 如果使用 CCMRAM，需要在启动文件中添加拷贝逻辑（类似 .data 段的拷贝）。

</details>

---

### 练习 7: 启动文件修改

**任务**: 修改启动文件，在 `Reset_Handler` 中添加一个"启动完成标志"：
- 在拷贝 .data 和清零 .bss 之后，向一个特定地址写入一个魔术数字
- 这个标志可以被 main() 检测，确认启动流程正常完成

**提示**: 选择一个不会被其他代码使用的 RAM 地址。

<details>
<summary>参考答案</summary>

```asm
/* 在 Reset_Handler 中，在调用 SystemInit 之前添加 */

    /* 设置启动完成标志 */
    ldr r0, =0x2000FFF0      /* 选择 RAM 末尾附近的一个地址 */
    ldr r1, =0xDEADBEEF      /* 魔术数字 */
    str r1, [r0]             /* 写入标志 */

    bl SystemInit
    bl main
```

在 C 代码中检测:

```c
#include <stdint.h>

#define BOOT_FLAG_ADDR  ((volatile uint32_t *)0x2000FFF0)
#define BOOT_MAGIC      0xDEADBEEF

int main(void) {
    if (*BOOT_FLAG_ADDR == BOOT_MAGIC) {
        /* 启动流程正常完成 */
        *BOOT_FLAG_ADDR = 0;  /* 清除标志 */
    }
    /* ... */
}
```

实际应用: 可以用这个机制检测是否发生了看门狗复位（如果标志还在，说明上次没有正常启动）。

</details>

---

### 练习 8: 链接脚本符号计算

**任务**: 给定以下链接脚本和代码，计算输出结果。

```ld
MEMORY {
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 64K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}

SECTIONS {
    .text : {
        *(.vectors)
        *(.text*)
        _etext = .;
    } > FLASH

    .data : {
        _sdata = .;
        *(.data*)
        _edata = .;
    } > RAM AT > FLASH

    .bss : {
        _sbss = .;
        *(.bss*)
        _ebss = .;
    } > RAM

    _estack = ORIGIN(RAM) + LENGTH(RAM);
}
```

```c
#include <stdio.h>

extern char _sdata, _edata, _sbss, _ebss, _estack, _etext;

int main(void) {
    printf("RAM start:      %p\n", (void *)&_sdata);
    printf("RAM end:        %p\n", (void *)&_ebss);
    printf("Stack top:      %p\n", (void *)&_estack);
    printf("Flash end:      %p\n", (void *)&_etext);
    return 0;
}
```

**假设**: .text 段大小为 8KB，.data 段大小为 1KB，.bss 段大小为 2KB。

**问题**: 每个 `printf` 会输出什么地址？

<details>
<summary>参考答案</summary>

计算过程:

- `RAM start (_sdata)` = `0x20000000`（RAM 起始地址）
- `.data` 段 1KB = `0x400` 字节
- `.bss` 段起始 (`_sbss`) = `0x20000000 + 0x400 = 0x20000400`
- `.bss` 段 2KB = `0x800` 字节
- `_ebss` = `0x20000400 + 0x800 = 0x20000C00`
- `_estack` = `0x20000000 + 0x5000 = 0x20005000`（RAM 末尾）
- `_etext` = `0x08000000 + 0x2000 = 0x08002000`（Flash 中 .text 结束）

输出:
```
RAM start:      0x20000000
RAM end:        0x20000C00
Stack top:      0x20005000
Flash end:      0x08002000
```

注意: 实际地址取决于链接顺序和对齐。这里假设没有额外的对齐填充。

</details>

---

## 完成标志

完成所有基础练习后，你应该能够：
- 阅读并理解基本的链接脚本
- 解释启动文件中每一步的作用
- 区分 .data、.bss、.rodata 段
- 理解 .weak 符号机制

完成进阶练习后，你应该能够：
- 自定义链接脚本段
- 修改启动文件添加自定义行为
- 计算链接脚本符号的地址值
