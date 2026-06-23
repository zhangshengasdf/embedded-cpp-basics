# 第02章 练习 — const与static关键字

## 基础练习

### 练习1: const指针辨析

**任务**: 编写代码声明以下三种指针，并尝试通过它们修改数据和指针本身：
1. 指向常量的指针 (`const T*`)
2. 常量指针 (`T* const`)
3. 两者兼具 (`const T* const`)

记录哪些操作会导致编译错误。

**提示**:
```c
uint8_t data[] = {1, 2, 3};

// 声明三种指针
const uint8_t* p1 = data;
uint8_t* const p2 = data;
const uint8_t* const p3 = data;

// 尝试修改
p1[0] = 0;   // ?
p1 = NULL;   // ?
p2[0] = 0;   // ?
p2 = NULL;   // ?
p3[0] = 0;   // ?
p3 = NULL;   // ?
```

**预期结果**:
- `const T*`: 可以改指针，不能改数据
- `T* const`: 可以改数据，不能改指针
- `const T* const`: 都不能改

---

### 练习2: const查找表

**任务**: 创建一个16项的正弦值查找表，编写查询函数。要求：
1. 查找表必须使用 `const` 修饰
2. 函数参数使用 `const` 保护
3. 使用 `arm-none-eabi-nm` 验证查找表在 `.rodata` 段

**提示**:
```c
static const uint16_t sin_table[16] = {
    0, 4096, 7936, 11008, 13056, 13824, 13056, 11008,
    7936, 4096, 0, -4096, -7936, -11008, -13056, -13824
};

uint16_t sin_lookup(uint32_t index) {
    // 实现边界检查和查询
}
```

**验证方法**:
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -c exercise2.c -o exercise2.o
arm-none-eabi-nm exercise2.o | grep sin_table
# 期望输出类似: 00000000 r sin_table  (小写r = .rodata)
```

---

### 练习3: static计数器

**任务**: 编写一个函数 `get_call_stats()`，使用 `static` 局部变量：
1. 统计函数被调用的总次数
2. 记录上一次传入的值
3. 返回当前值与上次值的差值

**提示**:
```c
int32_t get_call_stats(int32_t current_value) {
    static uint32_t call_count = 0;
    static int32_t last_value = 0;

    call_count++;
    int32_t diff = current_value - last_value;
    last_value = current_value;

    // 如何返回调用次数？可以用指针参数
    return diff;
}
```

**进阶**: 修改函数签名，通过指针参数返回调用次数。

---

### 练习4: 文件作用域验证

**任务**: 创建两个.c文件，各自定义同名的 `static` 变量和函数，验证它们互不干扰。

**文件结构**:
```
module_a.c:
    static uint32_t counter = 0;
    static void increment(void) { counter++; }
    uint32_t get_counter_a(void) { increment(); return counter; }

module_b.c:
    static uint32_t counter = 0;
    static void increment(void) { counter += 2; }
    uint32_t get_counter_b(void) { increment(); return counter; }
```

**验证方法**:
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -c module_a.c -o module_a.o
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -c module_b.c -o module_b.o
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb module_a.o module_b.o -o test.elf
# 如果链接成功，说明两个counter互不冲突
```

---

### 练习5: const参数保护

**任务**: 实现以下函数，确保输入参数不被修改：
1. `uint32_t count_char(const char* str, char target)` — 统计字符出现次数
2. `void reverse_copy(char* dest, const char* src)` — 反向复制字符串
3. `int32_t find_max(const int32_t* arr, uint32_t len)` — 查找最大值

**要求**: 所有只读参数必须使用 `const` 修饰。

---

## 进阶练习

### 练习6: const volatile应用

**任务**: 假设以下硬件寄存器地址：
- `0x40012000`: ADC状态寄存器（只读，位0=数据就绪）
- `0x40012004`: ADC数据寄存器（只读，12位有效数据）

编写一个完整的ADC读取函数：
1. 使用 `const volatile` 修饰寄存器指针
2. 等待数据就绪标志
3. 读取并返回数据
4. 包含超时机制

**提示**:
```c
static const volatile uint32_t* const ADC_SR = ...;
static const volatile uint32_t* const ADC_DR = ...;

uint32_t adc_read(void) {
    uint32_t timeout = 10000;
    // 等待数据就绪
    while (... && timeout > 0) {
        timeout--;
    }
    // 读取数据
    return ...;
}
```

**思考**: 为什么需要 `const` 和 `volatile` 两个关键字？去掉其中一个会怎样？

---

### 练习7: 模块封装

**任务**: 设计一个SPI驱动模块，要求：
1. 使用 `static` 隐藏所有内部状态和辅助函数
2. 只暴露必要的接口函数（init, send, receive, get_status）
3. 使用 `static const` 存放配置参数
4. 使用 `static volatile` 存放硬件寄存器指针

**接口设计**:
```c
// 对外接口（非static）
uint32_t spi_init(uint32_t speed_hz);
uint32_t spi_send(const uint8_t* data, uint32_t len);
uint32_t spi_receive(uint8_t* data, uint32_t max_len);
void spi_get_status(uint32_t* tx_count, uint32_t* rx_count, uint32_t* errors);
```

**要求**: 编写完整的 `.c` 文件，包含所有内部实现。

---

### 练习8: 内存分析

**任务**: 编写一个包含以下变量类型的程序，使用 `arm-none-eabi-nm` 分析各变量所在的段：

```c
const uint32_t version = 1;           // ?
uint32_t config = 2;                  // ?
uint32_t buffer[64];                  // ?
static uint32_t state = 0;           // ?
static uint32_t counter;             // ?
void foo(void) {
    uint32_t local = 0;              // ?
    static uint32_t persistent = 0;  // ?
}
```

**验证方法**:
```bash
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -c memory_test.c -o memory_test.o
arm-none-eabi-nm memory_test.o
```

**预期输出分析**:
- `R` 或 `r` = .rodata (Flash) — const变量
- `D` 或 `d` = .data (SRAM，初始值在Flash) — 已初始化全局/static
- `B` 或 `b` = .bss (SRAM) — 零初始化全局/static
- 栈上的局部变量不会出现在符号表中（编译器通过SP偏移访问）

---

## 自检标准

完成练习后，检查以下要点：

- [ ] 能够正确区分三种const指针的语义
- [ ] const变量确实存放在.rodata段（通过nm验证）
- [ ] static局部变量的值在函数调用间保持
- [ ] static全局变量不会导致多文件链接冲突
- [ ] static函数无法被其他文件调用（链接错误）
- [ ] const volatile组合能够正确用于只读硬件寄存器
- [ ] 能够使用static实现模块封装
