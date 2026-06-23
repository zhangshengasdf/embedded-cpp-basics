# GCC编译选项速查表

## 常用编译选项

| 选项 | 作用 | 示例 |
|------|------|------|
| -Wall | 启用所有警告 | arm-none-eabi-gcc -Wall main.c |
| -Wextra | 额外警告 | arm-none-eabi-gcc -Wextra main.c |
| -O0/-O1/-O2/-O3 | 优化级别 | arm-none-eabi-gcc -O2 main.c |
| -Os | 优化大小 | arm-none-eabi-gcc -Os main.c |
| -Og | 调试优化 | arm-none-eabi-gcc -Og main.c |
| -g | 生成调试信息 | arm-none-eabi-gcc -g main.c |
| -S | 只生成汇编 | arm-none-eabi-gcc -S main.c |
| -E | 只进行预处理 | arm-none-eabi-gcc -E main.c -o main.i |
| -c | 只编译不链接 | arm-none-eabi-gcc -c main.c |
| -o | 指定输出文件 | arm-none-eabi-gcc main.c -o firmware.elf |
| -save-temps | 保存中间文件 | arm-none-eabi-gcc -save-temps main.c |
| -mcpu | 指定CPU | arm-none-eabi-gcc -mcpu=cortex-m3 main.c |
| -mthumb | Thumb指令集 | arm-none-eabi-gcc -mthumb main.c |
| -march | 指定架构 | arm-none-eabi-gcc -march=armv7-m main.c |
| -mfloat-abi | 浮点ABI | arm-none-eabi-gcc -mfloat-abi=softfp main.c |
| -mfpu | 指定FPU | arm-none-eabi-gcc -mfpu=fv4-sp-d16 main.c |
| -std | 指定C标准 | arm-none-eabi-gcc -std=c99 main.c |
| -Werror | 警告当作错误 | arm-none-eabi-gcc -Werror main.c |
| -pedantic | 严格遵循标准 | arm-none-eabi-gcc -pedantic main.c |
| -D | 定义宏 | arm-none-eabi-gcc -DDEBUG=1 main.c |
| -I | 添加头文件路径 | arm-none-eabi-gcc -I./include main.c |
| -L | 添加库文件路径 | arm-none-eabi-gcc -L./lib main.c -lmylib |
| -T | 指定链接脚本 | arm-none-eabi-gcc -T link.ld main.c |
| -nostdlib | 不使用标准库 | arm-none-eabi-gcc -nostdlib main.c |
| -fno-builtin | 不使用内置函数 | arm-none-eabi-gcc -fno-builtin main.c |

## ARM特定选项

### CPU类型
- `-mcpu=cortex-m0` - Cortex-M0/M0+ (ARMv6-M)
- `-mcpu=cortex-m3` - Cortex-M3 (ARMv7-M)
- `-mcpu=cortex-m4` - Cortex-M4 (ARMv7E-M, FPU)
- `-mcpu=cortex-m7` - Cortex-M7 (ARMv7E-M, 双精度FPU)

### 架构
- `-march=armv6-m` - ARMv6-M 架构
- `-march=armv7-m` - ARMv7-M 架构
- `-march=armv7e-m` - ARMv7E-M 架构(含DSP指令)

### 浮点ABI
- `-mfloat-abi=soft` - 纯软件浮点
- `-mfloat-abi=softfp` - 硬件浮点,与soft兼容
- `-mfloat-abi=hard` - 纯硬件浮点

### FPU类型
- `-mfpu=fpv4-sp-d16` - 单精度FPU (Cortex-M4)
- `-mfpu=fpv5-sp-d16` - 单精度FPU (Cortex-M7)
- `-mfpu=fpv5-d16` - 双精度FPU (Cortex-M7)

## 常用命令组合

### 编译调试版本
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -g -O0 -Wall -Wextra main.c -o firmware.elf
```

### 编译发布版本
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -Os -Wall -Wextra main.c -o firmware.elf
```

### 编译Cortex-M4带FPU
```bash
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -O2 main.c -o firmware.elf
```

### 使用链接脚本
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -T STM32F103C8Tx_FLASH.ld startup.s main.c -o firmware.elf
```

### 生成反汇编
```bash
arm-none-eabi-gcc -S -mcpu=cortex-m3 -mthumb main.c -o main.s
```

### 生成预处理文件
```bash
arm-none-eabi-gcc -E -mcpu=cortex-m3 -mthumb main.c -o main.i
```

## 优化级别详解

### -O0 (无优化)
- 不进行任何优化
- 代码可读性好,适合调试
- 执行速度慢,代码体积大

### -O1 (基础优化)
- 减小代码体积,提高执行速度
- 保留一些调试信息

### -O2 (推荐优化)
- 常用的优化组合
- 平衡了代码体积和执行速度
- 适合大多数情况

### -O3 (激进优化)
- 包含-O2的所有优化
- 额外的循环展开、函数内联
- 可能增加代码体积

### -Os (优化大小)
- 优先减小代码体积
- 适合存储空间受限的场景
- 可能牺牲一些性能

### -Og (优化调试)
- 为调试优化的级别
- 保留调试信息的同时提供合理的优化

## 警告级别

### -Wall (常用警告)
- 启用所有常用的警告
- 推荐始终使用

### -Wextra (额外警告)
- 启用额外的警告
- 更严格地检查代码

### -Werror (警告当作错误)
- 将所有警告当作错误
- 适合CI/CD环境

### -pedantic (标准合规)
- 严格遵循ISO C标准
- 不接受编译器扩展

## 实用工具命令

### 查看段信息
```bash
arm-none-eabi-objdump -h firmware.elf
```

### 查看符号表
```bash
arm-none-eabi-nm -S firmware.elf
```

### 反汇编
```bash
arm-none-eabi-objdump -d firmware.elf
```

### 提取二进制文件
```bash
arm-none-eabi-objcopy -O binary firmware.elf firmware.bin
```

### 提取HEX文件
```bash
arm-none-eabi-objcopy -O ihex firmware.elf firmware.hex
```

### 查看大小
```bash
arm-none-eabi-size firmware.elf
```

## 编译多个文件

### 简单方式
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb file1.c file2.c file3.c -o firmware.elf
```

### 分步编译(推荐)
```bash
# 编译每个文件
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -c file1.c -o file1.o
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -c file2.c -o file2.o
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -c file3.c -o file3.o

# 链接
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb file1.o file2.o file3.o -o firmware.elf
```

### 使用Makefile
```makefile
CC = arm-none-eabi-gcc
CFLAGS = -mcpu=cortex-m3 -mthumb -O2 -Wall -Wextra

SRC = file1.c file2.c file3.c
OBJ = $(SRC:.c=.o)

firmware.elf: $(OBJ)
	$(CC) $(CFLAGS) $^ -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
```

## 调试相关

### 生成调试信息
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -g -O0 main.c -o firmware.elf
```

### 查看源代码行号信息
```bash
arm-none-eabi-objdump -S firmware.elf
```

### 查看调试信息
```bash
arm-none-eabi-readelf -w firmware.elf
```

## 参考资源

- [GCC官方文档](https://gcc.gnu.org/onlinedocs/)
- [ARM GCC选项](https://developer.arm.com/documentation/dui0472/m/the-arm-c-and-c--compilers/command-line-options)
- [Cortex-M编程指南](https://developer.arm.com/documentation/dui0552/latest/)