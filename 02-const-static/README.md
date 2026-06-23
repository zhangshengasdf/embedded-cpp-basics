# 第02章 · const与static关键字

> **目标**: 深入理解`const`和`static`关键字在嵌入式C语言中的作用、内存布局及典型应用。
>
> **前置知识**: 第01章 volatile关键字
>
> **适用平台**: STM32 / ARM Cortex-M / 通用嵌入式C

---

## TL;DR (30秒速读)

- `const` 修饰的变量存放在Flash的`.rodata`段，节省SRAM，且编译器会阻止意外修改
- `const` 指针有三种形式：指向常量的指针、常量指针、两者兼具
- `static` 局部变量在函数调用间保持值，存放在`.data`或`.bss`段
- `static` 全局变量/函数限制为文件内部可见（内部链接），是模块封装的重要手段
- 嵌入式中 `const` 用于只读查找表、配置参数；`static` 用于驱动状态管理、硬件计数器

---

## 1. const关键字

### 1.1 基本定义

`const` 关键字告诉编译器：**这个变量的值不应被修改**。编译器会在编译期检查是否有代码试图修改它。

```c
const uint32_t MAX_RETRIES = 3;

MAX_RETRIES = 5;  // ❌ 编译错误：assignment of read-only variable
```

### 1.2 const变量 vs #define宏

这是嵌入式开发中最常见的选择题：

```c
// 方式1: #define宏 — 预处理器文本替换
#define BUFFER_SIZE 256

// 方式2: const变量 — 有类型、有作用域
const uint32_t buffer_size = 256;
```

**对比表**:

| 特性 | `#define` | `const` |
|------|-----------|---------|
| 处理阶段 | 预处理（文本替换） | 编译（类型检查） |
| 类型安全 | 无 | 有 |
| 作用域 | 从定义到文件末尾 | 遵循块作用域 |
| 调试 | 符号不存在于调试信息中 | 可在调试器中查看 |
| 内存 | 不占用内存（直接替换） | 存放在Flash（.rodata） |
| 适用场景 | 条件编译、配置开关 | 有类型的常量值 |

**嵌入式建议**:
- 配置开关、条件编译 → `#define`
- 有类型的常量值（查找表、版本号） → `const`
- 寄存器地址 → 两者皆可，但 `#define` 更常见

### 1.3 const指针的三种形式

这是初学者最容易混淆的部分：

```c
uint8_t data[4] = {0x01, 0x02, 0x03, 0x04};

// 形式1: 指向常量的指针 — 指针可以改，指向的数据不能改
const uint8_t* ptr1 = data;
ptr1[0] = 0xFF;   // ❌ 编译错误：数据不可修改
ptr1 = NULL;      // ✅ 指针本身可以修改

// 形式2: 常量指针 — 指针不能改，指向的数据可以改
uint8_t* const ptr2 = data;
ptr2[0] = 0xFF;   // ✅ 数据可以修改
ptr2 = NULL;      // ❌ 编译错误：指针不可修改

// 形式3: 两者兼具 — 都不能改
const uint8_t* const ptr3 = data;
ptr3[0] = 0xFF;   // ❌ 编译错误
ptr3 = NULL;      // ❌ 编译错误
```

**记忆口诀**: `const` 修饰离它**最近**的东西。`const T*` 修饰数据，`T* const` 修饰指针。

### 1.4 const在函数参数中的应用

```c
// 参数保护：函数承诺不修改传入的数据
void process_packet(const uint8_t* data, uint32_t len) {
    // data[0] = 0;  // ❌ 编译器阻止修改
    for (uint32_t i = 0; i < len; i++) {
        // 只读取，不修改
        uint8_t byte = data[i];
        (void)byte;
    }
}

// 返回只读指针
const uint8_t* get_firmware_version(void) {
    static const uint8_t version[] = "v1.0.0";
    return version;
}
```

### 1.5 const与volatile的组合

在嵌入式中，`const volatile` 组合看似矛盾，实则非常实用：

```c
// 只读硬件寄存器 — 编译器不能优化，也不能写入
const volatile uint32_t* const ADC_DATA_REG = (uint32_t*)0x4001204C;

uint32_t read_adc(void) {
    // ✅ 每次都从硬件读取（volatile保证）
    // ✅ 不能意外写入（const保证）
    return *ADC_DATA_REG;
}
```

**适用场景**:
- 只读硬件状态寄存器
- 外设数据寄存器（只读方向）
- 被DMA修改的缓冲区（内容会变，但软件不应写入）

---

## 2. static关键字

### 2.1 static局部变量 — 保持状态

普通局部变量在函数退出后销毁，而 `static` 局部变量的生命周期贯穿整个程序：

```c
uint32_t get_call_count(void) {
    static uint32_t count = 0;  // 只初始化一次
    count++;
    return count;
}

// 调用结果
// get_call_count() → 1
// get_call_count() → 2
// get_call_count() → 3
```

**内存布局**: `static` 局局部变量存放在`.data`段（有初始值）或`.bss`段（零初始化），不在栈上。

### 2.2 static全局变量 — 文件作用域

默认的全局变量是**外部链接**的，其他文件可以通过 `extern` 访问。`static` 将其限制为**内部链接**：

```c
// driver_uart.c
static uint32_t uart_tx_count = 0;    // 只在本文件可见
static uint32_t uart_rx_count = 0;    // 其他文件无法访问

void uart_send(uint8_t data) {
    // ... 发送逻辑 ...
    uart_tx_count++;
}

uint32_t uart_get_tx_count(void) {
    return uart_tx_count;  // 通过函数暴露，而非直接暴露变量
}
```

**好处**:
- 避免命名冲突（不同模块可以有同名的 `static` 变量）
- 信息隐藏（模块内部状态不暴露）
- 更清晰的模块接口

### 2.3 static函数 — 内部链接

```c
// hal_gpio.c

// 内部辅助函数，不对外暴露
static void gpio_enable_clock(uint32_t port) {
    // ... 使能时钟 ...
}

static void gpio_set_mode(uint32_t port, uint32_t pin, uint32_t mode) {
    // ... 设置模式 ...
}

// 对外接口
void hal_gpio_init(uint32_t port, uint32_t pin, uint32_t mode) {
    gpio_enable_clock(port);     // 内部调用
    gpio_set_mode(port, pin, mode);
}

// 其他文件试图调用 gpio_enable_clock() 会得到链接错误
```

### 2.4 static在嵌入式中的典型用法

```c
// 状态机实现
typedef enum { STATE_IDLE, STATE_BUSY, STATE_ERROR } state_t;

state_t get_next_state(state_t current, uint32_t event) {
    // 状态转换表 — const + static
    static const state_t transition_table[3][3] = {
        /* IDLE  */ {STATE_BUSY, STATE_IDLE, STATE_ERROR},
        /* BUSY  */ {STATE_BUSY, STATE_IDLE, STATE_ERROR},
        /* ERROR */ {STATE_ERROR, STATE_ERROR, STATE_ERROR}
    };
    return transition_table[current][event];
}

// 环形缓冲区
static uint8_t rx_buffer[256];
static volatile uint32_t rx_head = 0;
static volatile uint32_t rx_tail = 0;
```

---

## 3. 内存布局

### 3.1 Flash与SRAM分布

```
Flash (ROM)                    SRAM
┌─────────────────────┐      ┌─────────────────────┐
│ .text (代码段)       │      │ .data (已初始化变量) │
│ - 程序指令           │      │ - 初始值从Flash加载  │
│ - 中断向量表         │      │ - 可读写             │
├─────────────────────┤      ├─────────────────────┤
│ .rodata (只读数据)   │      │ .bss (零初始化变量)  │
│ - const变量          │      │ - 启动时清零         │
│ - 字符串常量         │      │ - 不占Flash空间      │
│ - const查找表        │      ├─────────────────────┤
├─────────────────────┤      │ Heap (堆)           │
│ .data初始值          │      │ - malloc/free        │
│ - 启动时复制到SRAM   │      │ - 嵌入式中慎用       │
├─────────────────────┤      ├─────────────────────┤
│ .vector (向量表)     │      │ Stack (栈)          │
│ - 中断入口地址       │      │ - 局部变量           │
└─────────────────────┘      │ - 函数调用帧         │
                             │ - 向下增长           │
                             └─────────────────────┘
```

### 3.2 各类变量存放位置

| 变量声明 | 存放位置 | 段 | 说明 |
|----------|----------|-----|------|
| `const uint32_t x = 1;` | Flash | .rodata | 只读，不占SRAM |
| `const uint8_t tbl[] = {...};` | Flash | .rodata | 查找表、字体数据 |
| `uint32_t y = 42;` | SRAM（初始值在Flash） | .data | 已初始化全局变量 |
| `uint32_t z;` | SRAM | .bss | 零初始化全局变量 |
| `static uint32_t w = 5;` | SRAM（初始值在Flash） | .data | static局部/全局变量 |
| `void foo(void) { uint32_t a; }` | SRAM | Stack | 局部变量 |
| `uint32_t* p = malloc(4);` | SRAM | Heap | 动态分配 |

---

## 4. STM32应用实例

### 4.1 const用于设备配置表

```c
// 设备配置 — 存放在Flash，不占用宝贵的SRAM
static const struct {
    uint32_t baudrate;
    uint8_t  databits;
    uint8_t  stopbits;
    uint8_t  parity;
} uart_configs[] = {
    {115200, 8, 0, 0},  // UART1: 115200 8N1
    {9600,   8, 1, 0},  // UART2: 9600 8N1
};
```

### 4.2 static用于驱动状态

```c
// GPIO驱动 — static隐藏内部状态
static volatile uint32_t* const GPIOA_ODR = (uint32_t*)0x4001080C;
static uint32_t gpio_state = 0;

void gpio_set_pin(uint8_t pin) {
    gpio_state |= (1U << pin);
    *GPIOA_ODR = gpio_state;
}

void gpio_clear_pin(uint8_t pin) {
    gpio_state &= ~(1U << pin);
    *GPIOA_ODR = gpio_state;
}
```

### 4.3 const查找表

```c
// CRC-8查找表 — 256字节，只存放在Flash中
static const uint8_t crc8_table[256] = {
    0x00, 0x07, 0x0E, 0x09, 0x1C, 0x1B, 0x12, 0x15,
    0x38, 0x3F, 0x36, 0x31, 0x24, 0x23, 0x2A, 0x2D,
    // ... 共256项 ...
};

uint8_t crc8_calculate(const uint8_t* data, uint32_t len) {
    uint8_t crc = 0;
    for (uint32_t i = 0; i < len; i++) {
        crc = crc8_table[crc ^ data[i]];
    }
    return crc;
}
```

---

## 5. 常见陷阱

### 5.1 const变量不能用于数组大小（C89）

```c
// C89中不允许，C99的VLA可以但嵌入式不推荐
const uint32_t SIZE = 100;
uint8_t arr[SIZE];  // ⚠️ 某些编译器可能报错

// 推荐做法：用enum或#define
enum { BUFFER_SIZE = 100 };
uint8_t arr[BUFFER_SIZE];  // ✅ 总是安全的
```

### 5.2 static变量的初始化只执行一次

```c
void process(uint32_t value) {
    static uint32_t sum = 0;  // 只在第一次调用时初始化为0
    sum += value;
    // sum的值在函数调用间保持
}
```

### 5.3 不要在头文件中定义static变量

```c
// ❌ 错误：每个包含此头文件的.c文件都会创建独立的副本
// my_header.h
static uint32_t shared_value = 0;  // 不是真正的"共享"！

// ✅ 正确：在头文件中声明，在.c文件中定义
// my_header.h
extern uint32_t shared_value;
// my_module.c
static uint32_t shared_value = 0;  // 文件内部使用
```

---

## 6. 练习

### 基础练习

1. **const指针练习**: 编写代码声明三种形式的const指针，尝试修改数据和指针，观察编译器报错信息。

2. **const查找表**: 创建一个16项的正弦值查找表（`const uint16_t sin_table[16]`），编写函数通过索引查询。

3. **static计数器**: 编写一个函数，使用 `static` 局部变量统计被调用的次数，并返回调用间隔（两次调用的差值）。

4. **文件作用域**: 创建两个.c文件，各自定义同名的 `static` 变量，验证它们互不干扰。

5. **const参数保护**: 编写函数 `void copy_string(char* dest, const char* src, uint32_t max_len)`，确保源字符串不被修改。

### 进阶练习

6. **const volatile应用**: 假设地址 `0x40012000` 是一个只读ADC数据寄存器，编写使用 `const volatile` 修饰的读取函数，并解释为什么需要两个关键字。

7. **模块封装**: 设计一个UART驱动模块，使用 `static` 隐藏所有内部状态和辅助函数，只暴露必要的接口函数。

8. **内存分析**: 编写包含const、static、普通全局变量的程序，使用 `arm-none-eabi-nm` 分析各变量所在的段。

---

## 7. 知识检查清单

- [ ] 能够区分 `const` 变量与 `#define` 宏的适用场景
- [ ] 能够正确声明和使用三种形式的 `const` 指针
- [ ] 理解 `const` 变量存放在Flash的 `.rodata` 段
- [ ] 理解 `static` 局部变量的生命周期和初始化时机
- [ ] 理解 `static` 全局变量/函数的内部链接特性
- [ ] 能够使用 `static` 实现模块封装
- [ ] 理解 `const volatile` 组合的用途
- [ ] 能够使用 `arm-none-eabi-nm` 查看变量的段分配

---

## 下一章

[第03章 · 位操作与位域 →](../03-bit-operations/)
