# 嵌入式C/C++基础教程

> **目标**: 为STM32嵌入式开发打下坚实的C/C++语言基础

---

## 为什么需要这个教程?

在嵌入式开发中,尤其是ARM Cortex-M系列单片机(如STM32)的开发中,你需要深入理解C/C++语言的一些"隐藏特性":

- **volatile关键字** - 防止编译器优化破坏寄存器访问
- **const和static** - 理解内存布局和作用域
- **位操作** - 直接操作硬件寄存器的必备技能
- **内存模型** - 理解Flash/SRAM/栈/堆的区别
- **链接脚本和启动文件** - 程序如何从上电到运行
- **编译器优化** - 优化可能导致的问题
- **调试技术** - 快速定位和修复bug
- **原子操作和内存屏障** - 确保代码在多线程/中断环境下正确运行

这些知识在常规软件开发中很少用到,但在嵌入式开发中却是**必备的基础**。如果没有这些基础,你可能遇到无法解释的bug,代码莫名其妙不工作,或者根本无法理解STM32 HAL库的实现原理。

---

## 学习路径

本教程包含8个章节,建议按顺序学习:

```text
┌─────────────────────────────────────────────────────────────┐
│                    嵌入式C/C++基础教程                        │
└─────────────────────────────────────────────────────────────┘
                              │
           ┌──────────────────┼──────────────────┐
           │                  │                  │
           ▼                  ▼                  ▼
    01-volatile-keyword 02-const-static 03-bit-operations
           │                  │                  │
           └──────────────────┼──────────────────┘
                              │
           ┌──────────────────┼──────────────────┐
           │                  │                  │
           ▼                  ▼                  ▼
    04-memory-model 05-linker-startup 06-compiler-optimization
           │                  │                  │
           └──────────────────┼──────────────────┘
                              │
           ┌──────────────────┼──────────────────┐
           │                  │                  │
           ▼                  ▼                  ▼
    07-debugging 08-atomic-memory-barriers  完成!
```

### 章节概览

| 章节 | 主题 | 核心内容 | 预计时间 |
|------|------|----------|----------|
| 01 | volatile关键字 | 编译器优化、寄存器访问、中断标志 | 2小时 |
| 02 | const和static | 内存布局、作用域、链接属性 | 2小时 |
| 03 | 位操作 | 位掩码、位域、STM32位带操作 | 3小时 |
| 04 | 内存模型 | Flash/SRAM、栈、堆、内存映射 | 3小时 |
| 05 | 链接脚本和启动文件 | 链接过程、启动序列、向量表 | 3小时 |
| 06 | 编译器优化 | 优化级别、优化技术、volatile vs 优化 | 2小时 |
| 07 | 调试技术 | assert、GDB、常见bug排查 | 3小时 |
| 08 | 原子操作和内存屏障 | C11原子、内存屏障、中断安全 | 3小时 |

**总计**: 约21小时

---

## 与STM32教程的关联

本教程是[STM32嵌入式教程](../embedded-stm32/)的前置知识。学习本教程后,你将能够:

| STM32教程章节 | 对应本教程章节 | 原因 |
|--------------|---------------|------|
| GPIO控制 | 01-volatile, 03-bit-ops | 理解为什么寄存器需要volatile,掌握位操作 |
| 定时器 | 01-volatile, 03-bit-ops | 理解寄存器访问和位操作 |
| UART通信 | 01-volatile, 07-debugging | 理解中断标志和调试串口问题 |
| 中断 | 01-volatile, 08-atomic | 理解中断标志和原子操作 |
| 内存管理 | 02-const-static, 04-memory | 理解内存布局和静态分配 |
| 启动代码 | 05-linker-startup | 理解启动文件和链接脚本 |
| HAL库使用 | 01-volatile, 03-bit-ops, 04-memory | 理解HAL库的底层实现 |

在STM32教程中,我们会引用本教程的内容,帮助你理解更深入的知识。

---

## 预期学习效果

学完本教程后,你将能够:

### 语言层面
- ✅ 理解何时使用volatile,为什么编译器会优化掉某些代码
- ✅ 掌握const和static的正确用法,理解内存布局
- ✅ 熟练使用位操作,包括位掩码、位域、位带操作
- ✅ 理解STM32的内存映射,知道变量存放在哪里

### 系统层面
- ✅ 读懂链接脚本,理解段布局
- ✅ 理解启动文件,知道程序如何从上电到main()
- ✅ 理解编译器优化,避免优化导致的问题
- ✅ 掌握调试技术,快速定位bug

### 并发层面
- ✅ 理解原子操作的重要性
- ✅ 知道内存屏障的作用
- ✅ 掌握中断中的临界区保护

### 实战能力
- ✅ 能够编写高效的寄存器操作代码
- ✅ 能够阅读和理解HAL库的底层实现
- ✅ 能够独立解决编译器优化相关的问题
- ✅ 能够使用调试工具定位复杂bug

---

## 如何使用本教程

### 推荐学习方式

1. **按顺序学习** - 每一章都依赖前一章的知识
2. **动手实践** - 每一章都有示例代码,一定要编译和运行
3. **对比汇编** - 理解C代码如何翻译成汇编,这是深入理解的关键
4. **完成练习** - 每一章的练习题能巩固你的理解
5. **知识检查** - 每章末尾的检查清单确保你掌握了关键点

### 编译示例代码

每个章节的示例代码都可以用ARM GCC工具链编译:

```bash
# 编译示例
cd embedded-cpp-basics/01-volatile-keyword/examples
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -O0 -g correct.c -o correct.elf

# 生成汇编对比
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -O0 -S wrong.c -o wrong-O0.s
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -O2 -S wrong.c -o wrong-O2.s
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -O2 -S correct.c -o correct-O2.s
```

详细的编译选项说明请查看 [shared/gcc-flags.md](shared/gcc-flags.md)。

### 运行测试

每个章节都包含测试框架,你可以使用提供的test-framework.h来验证代码:

```c
#include "../shared/test-framework.h"

int test_example() {
    TEST_ASSERT(1 + 1 == 2);
    return 0;
}

int main() {
    TEST_RUN(test_example);
    return 0;
}
```

---

## 工具和环境

### 必需工具

- **arm-none-eabi-gcc** - ARM交叉编译工具链
- **arm-none-eabi-objdump** - 反汇编工具
- **arm-none-eabi-objcopy** - 二进制转换工具

### 可选工具

- **GDB** - 调试器
- **ST-Link / J-Link** - 硬件调试器
- **Make** - 构建工具

### 推荐IDE

- **VSCode** + Cortex-Debug插件
- **STM32CubeIDE** - ST官方IDE
- **CLion** + Embedded插件

---

## 参考资源

### 官方文档
- [ARM Cortex-M3编程手册](https://developer.arm.com/documentation/dui0552/latest/)
- [GCC官方文档](https://gcc.gnu.org/onlinedocs/)
- [C99标准文档](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1256.pdf)

### STM32资源
- [STM32F103参考手册](https://www.st.com/resource/en/reference_manual/cd00171190-stm32f101xx-medium-density-stm32f102xx-stm32f103xx-stm32f105xx-stm32f107xx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)
- [Cortex-M3技术参考手册](https://developer.arm.com/documentation/ddi0337/latest/)

### 在线资源
- [Arm Developer](https://developer.arm.com/)
- [Embedded.com](https://www.embedded.com/)
- [Stack Overflow - embedded tag](https://stackoverflow.com/questions/tagged/embedded)

---

## 常见问题 (FAQ)

### Q1: 我已经会C语言了,还需要学这些吗?
**A**: 嵌入式开发中的C语言有一些特殊要求,比如寄存器访问需要volatile、位操作、内存模型等。这些在桌面应用中很少遇到,但在嵌入式中是必备的。

### Q2: 学完这个教程就能开发STM32了吗?
**A**: 这个教程是基础,学完后你可以更好地理解STM32教程的内容。建议先学完这个,再开始STM32教程。

### Q3: 需要硬件吗?
**A**: 不需要。本教程的所有代码都可以在PC上编译,查看汇编输出即可理解原理。实际STM32开发需要开发板,那是STM32教程的内容。

### Q4: 可以跳过某些章节吗?
**A**: 不建议。每章的知识都是渐进的,后面的章节依赖前面的知识。特别是第1、3、4章是基础中的基础。

### Q5: 需要多长时间学完?
**A**: 按每章2-3小时计算,总共约21小时。如果你每天学习2小时,大约需要1-2周。

### Q6: 遇到问题怎么办?
**A**: 每章都有练习和示例代码。如果还有问题,可以查看[STM32教程](../embedded-stm32/)中的相关章节,或者查阅参考资源。

---

## 开始学习

现在,开始你的嵌入式C/C++基础之旅吧!

**[第01章 · volatile关键字深度剖析 →](01-volatile-keyword/)**

---

## 反馈和贡献

如果你在学习过程中发现任何问题或有改进建议,欢迎:
- 提交Issue
- 提交Pull Request
- 在讨论区留言

---

**版本**: 1.0.0
**最后更新**: 2026-06-22
**作者**: OpenCode Team
**许可**: MIT License