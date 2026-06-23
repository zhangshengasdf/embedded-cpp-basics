# 链接脚本详解

> 本文档解释STM32链接脚本的核心概念。链接脚本(.ld)告诉链接器如何将代码和数据放置到内存中。

---

## 1. MEMORY 命令

`MEMORY` 命令定义目标芯片的物理内存区域：

```ld
/* STM32F103C8T6 链接脚本片段 */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 64K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}
```

**属性说明**：

| 属性 | 含义 |
|------|------|
| `r`  | 可读 (read) |
| `w`  | 可写 (write) |
| `x`  | 可执行 (execute) |

**常见芯片内存配置**：

| 芯片 | Flash | SRAM |
|------|-------|------|
| STM32F103C8 | 64K @ 0x08000000 | 20K @ 0x20000000 |
| STM32F103CB | 128K @ 0x08000000 | 20K @ 0x20000000 |
| STM32F407VG | 1024K @ 0x08000000 | 128K @ 0x20000000 |
| STM32F429ZI | 2048K @ 0x08000000 | 256K @ 0x20000000 |

---

## 2. SECTIONS 命令

`SECTIONS` 命令定义代码和数据如何映射到内存区域：

```ld
SECTIONS
{
    /* 代码段 - 存放在Flash */
    .text :
    {
        . = ALIGN(4);
        *(.isr_vector)    /* 中断向量表 (必须在最前面) */
        *(.text)          /* 代码 */
        *(.text*)         /* 代码 (带后缀的) */
        *(.rodata)        /* 只读数据 (const变量) */
        *(.rodata*)
    } >FLASH

    /* 已初始化数据段 - 初始值存放在Flash, 运行时复制到SRAM */
    .data :
    {
        . = ALIGN(4);
        _sdata = .;       /* .data段起始符号 */
        *(.data)
        *(.data*)
        . = ALIGN(4);
        _edata = .;       /* .data段结束符号 */
    } >RAM AT> FLASH

    /* 未初始化数据段 - 存放在SRAM, 启动时清零 */
    .bss :
    {
        . = ALIGN(4);
        _sbss = .;        /* .bss段起始符号 */
        *(.bss)
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;        /* .bss段结束符号 */
    } >RAM

    /* 堆区域 */
    .heap (NOLOAD) :
    {
        . = ALIGN(8);
        _sheap = .;       /* 堆起始符号 */
        . = . + _Min_Heap_Size;
        . = ALIGN(8);
        _eheap = .;       /* 堆结束符号 */
    } >RAM
}
```

---

## 3. 符号解释

链接脚本中定义的符号可以在C代码中使用：

```c
/* 声明链接脚本中定义的符号 */
extern uint32_t _sdata;   /* .data段起始 */
extern uint32_t _edata;   /* .data段结束 */
extern uint32_t _sbss;    /* .bss段起始 */
extern uint32_t _ebss;    /* .bss段结束 */
extern uint32_t _sheap;   /* 堆起始 */
extern uint32_t _eheap;   /* 堆结束 */
extern uint32_t _estack;  /* 栈顶 */
```

### 3.1 段初始化

启动代码使用这些符号初始化内存：

```c
/* 启动代码中的初始化流程 */
void Reset_Handler(void)
{
    /* 1. 复制 .data 段从Flash到SRAM */
    uint32_t *src = &_sidata;   /* Flash中的初始值 */
    uint32_t *dst = &_sdata;    /* SRAM中的目标地址 */
    while (dst < &_edata) {
        *dst++ = *src++;
    }

    /* 2. 清零 .bss 段 */
    dst = &_sbss;
    while (dst < &_ebss) {
        *dst++ = 0;
    }

    /* 3. 跳转到main */
    main();
}
```

---

## 4. 最小链接脚本示例

适用于STM32F103C8T6的最小链接脚本：

```ld
/*
 * minimal_stm32f103.ld
 * STM32F103C8T6 最小链接脚本
 */

/* 内存定义 */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 64K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}

/* 栈大小定义 */
_Min_Heap_Size  = 0x200;   /* 512字节 */
_Min_Stack_Size = 0x400;   /* 1024字节 */

/* 入口点 */
ENTRY(Reset_Handler)

SECTIONS
{
    /* 中断向量表 - 必须在Flash起始位置 */
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } >FLASH

    /* 代码和只读数据 */
    .text :
    {
        . = ALIGN(4);
        *(.text)
        *(.text*)
        *(.rodata)
        *(.rodata*)
        . = ALIGN(4);
        _etext = .;
    } >FLASH

    /* 已初始化数据 (LMA在Flash, VMA在SRAM) */
    _sidata = LOADADDR(.data);
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } >RAM AT> FLASH

    /* 未初始化数据 */
    .bss :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss)
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } >RAM

    /* 堆 */
    .heap (NOLOAD) :
    {
        . = ALIGN(8);
        _sheap = .;
        . = . + _Min_Heap_Size;
        . = ALIGN(8);
        _eheap = .;
    } >RAM

    /* 栈 (放在RAM末尾, 向低地址生长) */
    .stack (NOLOAD) :
    {
        . = ALIGN(8);
        . = . + _Min_Stack_Size;
        . = ALIGN(8);
        _estack = .;
    } >RAM
}
```

---

## 5. 常用链接脚本命令

| 命令 | 用途 | 示例 |
|------|------|------|
| `ENTRY` | 设置程序入口点 | `ENTRY(Reset_Handler)` |
| `MEMORY` | 定义内存区域 | 见上文 |
| `SECTIONS` | 定义段布局 | 见上文 |
| `ALIGN` | 地址对齐 | `. = ALIGN(4);` |
| `KEEP` | 防止被优化删除 | `KEEP(*(.isr_vector))` |
| `NOLOAD` | 不加载到内存 | `.heap (NOLOAD)` |
| `AT>` | 指定加载地址 | `>RAM AT> FLASH` |
| `PROVIDE` | 定义可选符号 | `PROVIDE(_end = .);` |

---

## 6. 调试链接脚本

### 查看段信息

```bash
# 编译后查看段大小
arm-none-eabi-size firmware.elf

# 查看各段详细信息
arm-none-eabi-objdump -h firmware.elf

# 查看符号表
arm-none-eabi-nm -S firmware.elf

# 查看内存使用
arm-none-eabi-readelf -S firmware.elf
```

### 常见问题

1. **链接器报 "region FLASH overflowed"**
   - 代码超过Flash容量, 需要优化代码大小

2. **链接器报 "region RAM overflowed"**
   - 变量+栈+堆超过SRAM容量, 需要减少全局变量或栈大小

3. **程序不运行**
   - 检查中断向量表是否在Flash起始位置
   - 检查Reset_Handler入口点是否正确

---

## 参考

- [GNU LD Manual](https://sourceware.org/binutils/docs/ld/)
- [STM32 Linker Script Tutorial](https://community.st.com/t5/stm32-mcus/stm32-and-gcc-linker-script/ta-p/49771)
