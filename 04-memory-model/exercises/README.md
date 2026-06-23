# 第04章 · 练习

> 本章练习旨在加深对STM32内存模型的理解。建议按顺序完成。

---

## 基础练习

### 练习1: 识别内存段

**题目**: 以下变量分别位于哪个内存段？

```c
uint32_t a = 10;
uint32_t b;
const uint32_t c = 20;
static uint32_t d = 30;
static uint32_t e;
volatile uint32_t f = 40;
```

**要求**: 写出每个变量的段名（.data / .bss / .rodata）。

<details>
<summary>提示</summary>

- 有初始值的非const全局变量 → .data
- 无初始值的全局变量 → .bss
- const变量 → .rodata
- static规则同上（static只影响链接范围, 不影响段归属）
</details>

<details>
<summary>答案</summary>

| 变量 | 段 | 原因 |
|------|-----|------|
| a | .data | 有初始值的全局变量 |
| b | .bss | 无初始值的全局变量 |
| c | .rodata | const变量存放在Flash |
| d | .data | 有初始值的static变量 |
| e | .bss | 无初始值的static变量 |
| f | .data | volatile不影响段归属, 有初始值 |

</details>

---

### 练习2: 栈生长方向

**题目**: 编写一个递归函数, 通过打印局部变量地址来验证栈的生长方向。

**要求**:
- 递归5层
- 每层打印局部变量地址
- 判断栈向高地址还是低地址生长

<details>
<summary>参考代码</summary>

```c
#include <stdio.h>
#include <stdint.h>

void stack_test(int depth) {
    uint32_t local = (uint32_t)depth;
    printf("depth=%d addr=%p\n", depth, (void*)&local);
    if (depth < 5) {
        stack_test(depth + 1);
    }
}

int main(void) {
    stack_test(0);
    return 0;
}
```

ARM Cortex-M上应该看到地址递减（栈向低地址生长）。
</details>

---

### 练习3: 局部变量大小估算

**题目**: 估算以下函数的栈帧大小：

```c
void process(void) {
    uint8_t buf[256];
    uint32_t count;
    uint16_t flags;
    char name[32];
    // ...
}
```

**要求**: 计算局部变量总大小（考虑对齐）。

<details>
<summary>提示</summary>

- buf: 256字节
- count: 4字节 (uint32_t)
- flags: 2字节 (uint16_t)
- name: 32字节
- 注意4字节对齐
</details>

<details>
<summary>答案</summary>

```
buf:    256 字节
count:    4 字节
flags:    2 字节 + 2字节填充(对齐)
name:    32 字节
───────────────
总计:   296 字节 (不含栈帧管理开销)
```

实际栈帧还会包含保存的寄存器、返回地址等, 通常额外增加16-32字节。
</details>

---

### 练习4: malloc返回值检查

**题目**: 以下代码有什么问题？如何修复？

```c
void bad_code(void) {
    uint8_t *buf = malloc(1024);
    buf[0] = 0xAA;  // 这里可能出问题
    // ... 使用buf
    free(buf);
}
```

<details>
<summary>答案</summary>

问题: 没有检查malloc是否返回NULL。在嵌入式系统中, 堆空间有限, malloc可能失败。

```c
void good_code(void) {
    uint8_t *buf = malloc(1024);
    if (buf == NULL) {
        // 处理分配失败
        return;
    }
    buf[0] = 0xAA;
    // ... 使用buf
    free(buf);
    buf = NULL;  // 防止悬空指针
}
```
</details>

---

### 练习5: .bss段清零验证

**题目**: 验证未初始化的全局变量是否确实为0。

**要求**: 编写程序声明多个未初始化的全局变量, 打印它们的值。

<details>
<summary>参考代码</summary>

```c
#include <stdio.h>
#include <stdint.h>

uint32_t global_a;
uint32_t global_b;
uint8_t global_arr[16];

int main(void) {
    printf("global_a   = %u\n", global_a);
    printf("global_b   = %u\n", global_b);

    int all_zero = 1;
    for (int i = 0; i < 16; i++) {
        if (global_arr[i] != 0) {
            all_zero = 0;
            break;
        }
    }
    printf("global_arr = %s\n", all_zero ? "全零" : "非零");

    return 0;
}
```

启动代码会将.bss段清零, 所以输出应为全零。
</details>

---

## 进阶练习

### 练习6: 堆碎片化观察

**题目**: 编写程序演示堆碎片化, 并记录malloc失败时的总空闲空间。

**要求**:
1. 分配10个100字节的块
2. 释放偶数索引的块
3. 尝试分配200字节的块
4. 记录结果

<details>
<summary>提示</summary>

```c
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    void *ptrs[10];

    // 分配
    for (int i = 0; i < 10; i++) {
        ptrs[i] = malloc(100);
    }

    // 释放偶数块
    for (int i = 0; i < 10; i += 2) {
        free(ptrs[i]);
    }

    // 尝试分配大块
    void *big = malloc(200);
    printf("分配200字节: %s\n", big ? "成功" : "失败");

    // 清理
    if (big) free(big);
    for (int i = 1; i < 10; i += 2) {
        free(ptrs[i]);
    }

    return 0;
}
```
</details>

---

### 练习7: 静态缓冲区替代方案

**题目**: 将以下使用malloc的代码改写为静态分配：

```c
void collect_data(size_t max_samples) {
    uint32_t *samples = malloc(max_samples * sizeof(uint32_t));
    if (!samples) return;

    // 收集数据...
    for (size_t i = 0; i < max_samples; i++) {
        samples[i] = read_sensor();
    }

    process(samples, max_samples);
    free(samples);
}
```

**要求**: 使用静态数组, 处理max_samples超过数组大小的情况。

<details>
<summary>参考答案</summary>

```c
#define MAX_SAMPLES 256

static uint32_t samples[MAX_SAMPLES];  // 静态分配

void collect_data(size_t max_samples) {
    if (max_samples > MAX_SAMPLES) {
        max_samples = MAX_SAMPLES;  // 限制大小
    }

    // 收集数据
    for (size_t i = 0; i < max_samples; i++) {
        samples[i] = read_sensor();
    }

    process(samples, max_samples);
    // 无需free
}
```
</details>

---

### 练习8: 内存池实现

**题目**: 实现一个简单的固定大小内存池。

**要求**:
- 预分配N个固定大小的块
- 实现alloc和free函数
- alloc返回空闲块, free释放块
- 分配/释放时间复杂度O(1)

<details>
<summary>参考代码框架</summary>

```c
#include <stdint.h>
#include <string.h>

#define BLOCK_SIZE  64
#define BLOCK_COUNT 32

static uint8_t pool_memory[BLOCK_COUNT][BLOCK_SIZE];
static uint8_t pool_used[BLOCK_COUNT];  // 0=空闲, 1=已用

void pool_init(void) {
    memset(pool_used, 0, sizeof(pool_used));
}

void *pool_alloc(void) {
    for (int i = 0; i < BLOCK_COUNT; i++) {
        if (!pool_used[i]) {
            pool_used[i] = 1;
            return pool_memory[i];
        }
    }
    return NULL;  // 池已满
}

void pool_free(void *ptr) {
    if (ptr == NULL) return;

    // 计算索引
    ptrdiff_t offset = (uint8_t*)ptr - pool_memory[0];
    if (offset >= 0 && offset < (ptrdiff_t)sizeof(pool_memory)) {
        int index = (int)(offset / BLOCK_SIZE);
        pool_used[index] = 0;
    }
}
```

思考: 如何用链表实现O(1)的free?
</details>

---

## 思考题

1. **为什么嵌入式系统要避免使用malloc?**
   - 考虑: 实时性、可靠性、碎片化

2. **栈溢出会导致什么后果?**
   - 考虑: 数据损坏、HardFault、安全漏洞

3. **如何确定STM32项目的栈大小?**
   - 考虑: 静态分析、运行时测量、安全余量
