# 启动文件逐行注释解析

本文档对 `simple-startup.s` 进行逐行注释，帮助理解每一行汇编代码的作用。

---

## 文件头部分

```asm
    .syntax unified
```
- **作用**: 告诉汇编器使用"统一语法"（Unified Syntax）
- **为什么**: ARM 和 Thumb 指令集有不同的语法风格，统一语法让两者可以混用
- **Cortex-M**: 必须使用，因为 Cortex-M 只支持 Thumb 指令集

```asm
    .cpu cortex-m4
```
- **作用**: 指定目标 CPU 型号
- **为什么**: 让汇编器知道可以使用哪些指令（如 Cortex-M4 支持 DSP 指令）
- **影响**: 如果写了不支持的指令，汇编时会报错

```asm
    .thumb
```
- **作用**: 切换到 Thumb 指令模式
- **为什么**: Cortex-M 内核只支持 Thumb/Thumb-2 指令集，不支持 ARM 指令集
- **注意**: 所有 Cortex-M 代码都必须是 Thumb 模式

---

## 向量表部分

```asm
    .section .vectors, "a"
```
- **作用**: 开始一个新的段，名字叫 `.vectors`
- **"a"**: allocatable，表示这个段会被分配到内存中
- **为什么单独一个段**: 链接脚本中用 `*(.vectors)` 把它放在 Flash 最前面

```asm
    .align 2
```
- **作用**: 4 字节对齐（2^2 = 4）
- **为什么**: ARM 要求 32 位数据（.word）必须 4 字节对齐
- **对齐原理**: 如果当前位置不是 4 的倍数，填充 0 直到对齐

```asm
    .global __Vectors
```
- **作用**: 声明 `__Vectors` 为全局符号
- **为什么**: 让链接器和其他文件可以看到这个符号
- **类似 C**: 相当于 `extern` 声明

```asm
__Vectors:
```
- **作用**: 定义一个标签（label），代表当前地址
- **本质**: `__Vectors` 就是一个地址常量，值等于它所在的位置

```asm
    .word _stack_top
```
- **作用**: 在当前位置存放一个 32 位值，值是 `_stack_top` 符号的地址
- **含义**: 向量表第一个条目 = 初始栈指针值
- **硬件行为**: Cortex-M 上电时自动读取这个值加载到 MSP 寄存器
- **_stack_top**: 由链接脚本定义，通常是 RAM 末尾地址

```asm
    .word Reset_Handler
```
- **作用**: 存放 `Reset_Handler` 函数的地址
- **含义**: 向量表第二个条目 = 复位处理函数入口
- **硬件行为**: Cortex-M 读取这个地址，跳转到 `Reset_Handler` 执行

```asm
    .word NMI_Handler
    .word HardFault_Handler
    .word MemManage_Handler
    .word BusFault_Handler
    .word UsageFault_Handler
```
- **作用**: 定义异常处理函数的入口地址
- **顺序很重要**: 必须严格按照 ARM 架构手册定义的顺序
- **偏移量**: 每个条目 4 字节，NMI 在偏移 0x08，HardFault 在 0x0C...

```asm
    .word 0                  /* 0x1C: 保留 */
    .word 0                  /* 0x20: 保留 */
    .word 0                  /* 0x24: 保留 */
    .word 0                  /* 0x28: 保留 */
```
- **作用**: 保留位置，必须填 0
- **为什么**: 这些位置是 ARM 架构预留给未来扩展的

---

## Reset_Handler 部分

```asm
    .section .text.Reset_Handler
```
- **作用**: 创建一个新的代码段，名字是 `.text.Reset_Handler`
- **为什么**: 把 Reset_Handler 放在单独的子段中，方便链接脚本精确定位
- **GCC 惯例**: 用 `.` 分隔的段名，链接时可以用 `*(.text*)` 通配匹配

```asm
    .align 2
```
- **作用**: 4 字节对齐
- **为什么**: ARM 指令必须对齐，否则会产生对齐错误

```asm
    .global Reset_Handler
```
- **作用**: 导出 `Reset_Handler` 符号
- **为什么**: 链接脚本中 `ENTRY(Reset_Handler)` 需要引用它

```asm
    .type Reset_Handler, %function
```
- **作用**: 告诉汇编器 `Reset_Handler` 是一个函数
- **为什么**: 生成正确的 ELF 符号信息，便于调试器识别
- **调试影响**: GDB 可以正确显示函数名和调用栈

```asm
Reset_Handler:
```
- **作用**: 定义函数入口标签
- **PC 指针**: 执行到这里时，PC 的值就是 `Reset_Handler` 的地址

---

## 步骤 1: 拷贝 .data 段

```asm
    ldr r0, =_sdata
```
- **ldr**: Load Register，从内存加载数据到寄存器
- **=符号**: 伪指令，实际生成一条从"文字池"（literal pool）加载的指令
- **效果**: `r0 = _sdata 的地址值`
- **_sdata**: 由链接脚本定义，是 .data 段在 RAM 中的起始地址

```asm
    ldr r1, =_edata
```
- **效果**: `r1 = _edata 的地址值`
- **_edata**: .data 段在 RAM 中的结束地址

```asm
    ldr r2, =_ldata
```
- **效果**: `r2 = _ldata 的地址值`
- **_ldata**: .data 段在 Flash 中的起始地址（加载地址 LMA）
- **为什么需要**: 烧录时 .data 的初始值存在 Flash 里，需要拷贝到 RAM

```asm
copy_data_loop:
```
- **作用**: 循环开始标签

```asm
    cmp r0, r1
```
- **cmp**: Compare，比较 r0 和 r1（实际执行 r0 - r1，只更新标志位）
- **目的**: 判断是否拷贝完成（当前地址 >= 结束地址）

```asm
    bge copy_data_done
```
- **bge**: Branch if Greater or Equal，如果大于等于则跳转
- **条件**: 当 r0 >= r1 时跳转到 `copy_data_done`
- **含义**: 所有数据都拷贝完了

```asm
    ldr r3, [r2], #4
```
- **ldr r3, [r2]**: 从 r2 指向的地址读取 4 字节，存入 r3
- **, #4**: 后索引偏移，读取后 r2 += 4
- **含义**: 从 Flash 读取一个 32 位值，然后地址指针前进

```asm
    str r3, [r0], #4
```
- **str**: Store Register，将 r3 的值写入 r0 指向的地址
- **, #4**: 写入后 r0 += 4
- **含义**: 写入 RAM，然后目标地址前进

```asm
    b copy_data_loop
```
- **b**: Branch，无条件跳转
- **含义**: 回到循环开头，继续拷贝下一个字

---

## 步骤 2: 清零 .bss 段

```asm
    ldr r0, =_sbss
    ldr r1, =_ebss
    mov r2, #0
```
- **mov r2, #0**: 将立即数 0 移动到 r2
- **目的**: r2 = 0，用于写入 .bss 段

```asm
zero_bss_loop:
    cmp r0, r1
    bge zero_bss_done
    str r2, [r0], #4
    b zero_bss_loop
```
- **逻辑**: 和拷贝 .data 类似，但不是从 Flash 读，而是直接写 0
- **每次写 4 字节**: 因为 r2 是 32 位寄存器

---

## 步骤 3: 调用 SystemInit

```asm
    bl SystemInit
```
- **bl**: Branch with Link，带链接的跳转（函数调用）
- **效果**: 跳转到 SystemInit，同时把返回地址存入 LR（r14）
- **SystemInit**: 通常由芯片厂商提供，配置时钟和 Flash

---

## 步骤 4: 跳转到 main

```asm
    bl main
```
- **效果**: 跳转到 main 函数
- **返回**: main 返回后，执行下一条指令

```asm
main_return_loop:
    b main_return_loop
```
- **作用**: 死循环
- **为什么**: main() 正常不应该返回。如果返回了，进入死循环防止程序跑飞
- **调试**: 如果程序卡在这里，说明 main 函数意外返回了

---

## .weak 符号部分

```asm
    .weak SystemInit
    .type SystemInit, %function
SystemInit:
    bx lr
```

- **.weak SystemInit**: 声明 `SystemInit` 为弱符号
- **效果**:
  - 如果用户在 C 代码中定义了 `void SystemInit(void)`，链接器使用用户的版本
  - 如果用户没有定义，使用这里的默认实现（直接返回）
- **bx lr**: 跳转到 LR 寄存器中的地址（即返回到调用者）

```asm
    .weak NMI_Handler
    .thumb_set NMI_Handler, Default_Handler
```

- **.weak NMI_Handler**: 声明 NMI_Handler 为弱符号
- **.thumb_set NMI_Handler, Default_Handler**: 让 NMI_Handler 默认指向 Default_Handler
- **效果**: 如果用户没有定义 NMI_Handler，中断触发时会进入 Default_Handler（死循环）

---

## Default_Handler 部分

```asm
    .section .text.Default_Handler
    .align 2
    .global Default_Handler
    .type Default_Handler, %function

Default_Handler:
    b Default_Handler
```

- **作用**: 所有未覆盖中断的默认处理函数
- **行为**: 死循环
- **调试技巧**: 在调试器中，如果程序停在 Default_Handler，查看 LR 寄存器可以确定是哪个中断触发的

---

## 栈空间预留

```asm
    .section .stack
    .align 3
    .global _stack_top

    .equ Stack_Size, 0x400
    .space Stack_Size
_stack_top:
```

- **.section .stack**: 定义栈段
- **.align 3**: 8 字节对齐（2^3 = 8），AAPCS 要求 8 字节对齐
- **.equ Stack_Size, 0x400**: 定义常量 Stack_Size = 1024 字节
- **.space Stack_Size**: 预留 1024 字节空间
- **_stack_top**: 标签，指向栈顶（RAM 中栈的最高地址）
- **栈增长方向**: Cortex-M 的栈向低地址增长，所以栈顶在高地址

---

## 完整的启动时序图

```
时间线 ─────────────────────────────────────────────────────►

[上电/复位]
    │
    ├── Cortex-M 硬件自动执行:
    │   ├── 读取 0x08000000 → _stack_top → MSP
    │   └── 读取 0x08000004 → Reset_Handler → PC
    │
    ▼
[Reset_Handler 开始执行]
    │
    ├── ldr r0, =_sdata      ← 读取 .data 段 RAM 起始地址
    ├── ldr r1, =_edata      ← 读取 .data 段 RAM 结束地址
    ├── ldr r2, =_ldata      ← 读取 .data 段 Flash 起始地址
    │
    ├── 拷贝循环:
    │   ├── ldr r3, [r2], #4 ← 从 Flash 读
    │   ├── str r3, [r0], #4 ← 写入 RAM
    │   └── 重复直到 r0 >= r1
    │
    ├── ldr r0, =_sbss       ← 读取 .bss 段起始地址
    ├── ldr r1, =_ebss       ← 读取 .bss 段结束地址
    │
    ├── 清零循环:
    │   ├── str r2, [r0], #4 ← 写入 0
    │   └── 重复直到 r0 >= r1
    │
    ├── bl SystemInit        ← 调用系统初始化（时钟配置）
    │
    └── bl main              ← 进入用户代码
```

---

## 常见问题

### Q: 为什么 .data 段需要从 Flash 拷贝到 RAM？

A: 因为已初始化的全局变量需要有初始值。RAM 掉电丢失，所以初始值必须保存在 Flash 中。上电后，启动代码把初始值从 Flash 拷贝到 RAM。

### Q: 为什么 .bss 段不需要从 Flash 拷贝？

A: 因为 .bss 段全是零，不需要存储实际数据。只需要在 RAM 中清零即可，节省 Flash 空间。

### Q: 如果 .data 段很大，拷贝会不会很慢？

A: 是的。如果已初始化的全局变量很多，启动时间会变长。在对启动时间敏感的应用中，应尽量减少大数组的初始化。

### Q: 栈溢出会怎样？

A: 栈向低地址增长，如果溢出会覆盖 .bss 段或 .data 段的数据。这不会产生硬件错误（除非你写到了非法地址），但会导致变量被意外修改，非常难调试。

### Q: .weak 和 .global 有什么区别？

A:
- `.global`: 强符号，必须定义
- `.weak`: 弱符号，可以不定义（有默认值）
- 如果同时有强符号和弱符号，链接器使用强符号
