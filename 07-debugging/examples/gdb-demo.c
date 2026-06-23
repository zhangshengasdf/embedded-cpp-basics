/**
 * gdb-demo.c —— GDB 调试示例
 *
 * 本文件包含故意设计的函数，用于练习 GDB 调试技巧：
 *   - 设置断点
 *   - 单步执行（next / step）
 *   - 查看变量值（print）
 *   - 查看调用栈（backtrace）
 *   - 查看内存（x 命令）
 *   - 查看寄存器（info registers）
 *
 * 编译（必须带 -g 调试信息）：
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -g gdb-demo.c -o gdb-demo.elf
 *
 * 启动 GDB：
 *   arm-none-eabi-gdb gdb-demo.elf
 *
 * 推荐 GDB 练习流程：
 *   (gdb) break main                    # 在 main 设断点
 *   (gdb) run                           # 运行到断点
 *   (gdb) next                          # 单步（不进入函数）
 *   (gdb) step                          # 单步（进入 calculate 函数）
 *   (gdb) print a                       # 查看参数 a
 *   (gdb) print b                       # 查看参数 b
 *   (gdb) print sum                     # 查看局部变量
 *   (gdb) backtrace                     # 查看调用栈
 *   (gdb) info locals                   # 查看所有局部变量
 *   (gdb) continue                      # 继续运行
 *
 * C99 标准，适用于 arm-none-eabi-gcc
 */

#include <stdint.h>

/* ========================================================================
 * 工具函数：模拟硬件寄存器读取
 * ======================================================================== */

/* 模拟的硬件寄存器地址 */
#define FAKE_STATUS_REG   (*(volatile uint32_t *)0x40000000)
#define FAKE_DATA_REG     (*(volatile uint32_t *)0x40000004)

static volatile uint32_t fake_status = 0x01;  /* 模拟状态寄存器 */
static volatile uint32_t fake_data   = 0x42;  /* 模拟数据寄存器 */

/**
 * @brief 读取传感器数据（模拟）
 * @return 传感器值
 *
 * GDB 调试技巧：
 *   (gdb) break read_sensor
 *   (gdb) print fake_status
 *   (gdb) print fake_data
 */
uint32_t read_sensor(void) {
    /* 在实际 STM32 中，这里会读取 ADC 或 I2C 传感器 */
    uint32_t status = fake_status;  /* GDB: p status */
    uint32_t data   = fake_data;    /* GDB: p data */

    if (status & 0x01) {            /* 数据就绪？ */
        return data;
    }
    return 0;  /* 数据未就绪 */
}

/* ========================================================================
 * 核心计算函数
 * ======================================================================== */

/**
 * @brief 计算 (a + b) * (a - b)
 * @param a 第一个操作数
 * @param b 第二个操作数
 * @return 计算结果
 *
 * GDB 调试练习：
 *   (gdb) break calculate
 *   (gdb) step
 *   (gdb) print a
 *   (gdb) print b
 *   (gdb) next  (执行到 sum 那行)
 *   (gdb) print sum
 *   (gdb) next  (执行到 diff 那行)
 *   (gdb) print diff
 */
int32_t calculate(int32_t a, int32_t b) {
    int32_t sum  = a + b;    /* GDB: p sum  → 应该是 7 */
    int32_t diff = a - b;    /* GDB: p diff → 应该是 -1 */
    int32_t result = sum * diff;  /* GDB: p result → 应该是 -7 */
    return result;
}

/**
 * @brief 数组求和
 * @param arr 数组指针
 * @param len 数组长度
 * @return 元素之和
 *
 * GDB 调试练习：
 *   (gdb) break array_sum
 *   (gdb) print *arr@len        # 查看整个数组
 *   (gdb) print arr[2]          # 查看第3个元素
 *   (gdb) watch sum             # 设置观察点，sum 变化时中断
 */
uint32_t array_sum(const uint32_t *arr, uint32_t len) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < len; i++) {
        sum += arr[i];   /* GDB: 每次循环 p sum, p i */
    }
    return sum;
}

/**
 * @brief 查找数组中的最大值
 * @param arr 数组指针
 * @param len 数组长度
 * @return 最大值
 *
 * GDB 调试练习：
 *   (gdb) break find_max
 *   (gdb) print *arr@len
 *   (gdb) next (逐步执行循环)
 *   (gdb) print max_val
 *   (gdb) print i
 */
uint32_t find_max(const uint32_t *arr, uint32_t len) {
    uint32_t max_val = arr[0];
    for (uint32_t i = 1; i < len; i++) {
        if (arr[i] > max_val) {
            max_val = arr[i];  /* GDB: p max_val 更新 */
        }
    }
    return max_val;
}

/* ========================================================================
 * 递归函数（练习调用栈观察）
 * ======================================================================== */

/**
 * @brief 递归计算阶乘
 * @param n 输入值
 * @return n!
 *
 * GDB 调试练习：
 *   (gdb) break factorial
 *   (gdb) run
 *   (gdb) print n
 *   (gdb) continue              # 会再次中断（递归调用）
 *   (gdb) backtrace             # 查看递归深度
 *   (gdb) info locals           # 每层的 n 值不同
 *   (gdb) finish                # 执行到当前函数返回
 */
uint32_t factorial(uint32_t n) {
    if (n <= 1) {
        return 1;               /* 递归终止条件 */
    }
    uint32_t result = n * factorial(n - 1);  /* GDB: s 进入递归 */
    return result;
}

/**
 * @brief 递归计算斐波那契数列
 * @param n 第 n 项
 * @return fib(n)
 *
 * GDB 调试练习：
 *   (gdb) break fibonacci
 *   (gdb) print n
 *   (gdb) backtrace             # 递归调用栈会很深
 *   (gdb) bt 5                  # 只看最近5层
 */
uint32_t fibonacci(uint32_t n) {
    if (n <= 1) {
        return n;
    }
    return fibonacci(n - 1) + fibonacci(n - 2);
}

/* ========================================================================
 * 指针操作（练习内存查看）
 * ======================================================================== */

/**
 * @brief 结构体操作示例
 *
 * GDB 调试练习：
 *   (gdb) break struct_demo
 *   (gdb) print sensor
 *   (gdb) print sensor.name
 *   (gdb) print &sensor         # 查看结构体地址
 *   (gdb) x/16xb &sensor       # 查看结构体的内存布局
 */
typedef struct {
    uint32_t id;
    int32_t  value;
    uint8_t  status;
    uint8_t  reserved[3];  /* 对齐填充 */
} sensor_data_t;

void struct_demo(void) {
    sensor_data_t sensor;
    sensor.id     = 1;
    sensor.value  = 2500;    /* 传感器值，如温度 25.00°C */
    sensor.status = 0x01;    /* 数据有效 */

    /* 模拟处理 */
    (void)sensor.value;
}

/**
 * @brief 指针操作示例
 *
 * GDB 调试练习：
 *   (gdb) break pointer_demo
 *   (gdb) print buf
 *   (gdb) print *buf@10        # 查看10个元素
 *   (gdb) x/10xb buf           # 以字节查看内存
 *   (gdb) print (uint32_t*)buf # 以32位指针查看
 */
void pointer_demo(void) {
    uint8_t buf[16];

    /* 填充数据 */
    for (uint8_t i = 0; i < 16; i++) {
        buf[i] = i * 2;
    }

    /* 指针操作 */
    uint8_t *ptr = buf;         /* GDB: p ptr */
    ptr += 4;                   /* GDB: p ptr (地址变化) */
    uint8_t val = *ptr;         /* GDB: p val → 应该是 8 */
    (void)val;
}

/* ========================================================================
 * 调用栈练习函数
 * ======================================================================== */

/**
 * @brief 三层函数调用链
 *
 * GDB 调试练习：
 *   (gdb) break func_c
 *   (gdb) run
 *   (gdb) backtrace             # 会看到 main → func_a → func_b → func_c
 *   (gdb) info args             # 查看当前函数参数
 *   (gdb) up                    # 上移一层栈帧
 *   (gdb) info locals           # 查看上一层的局部变量
 *   (gdb) down                  # 下移一层栈帧
 */
void func_c(uint32_t value) {
    uint32_t result = value * 2;  /* GDB: p result */
    (void)result;
}

void func_b(uint32_t value) {
    uint32_t temp = value + 10;   /* GDB: p temp */
    func_c(temp);
}

void func_a(uint32_t value) {
    uint32_t temp = value * 3;    /* GDB: p temp */
    func_b(temp);
}

/* ========================================================================
 * 主函数
 * ======================================================================== */

/*
 * 注意：在裸机 STM32 环境下，main() 由启动代码调用。
 * 这里提供一个逻辑完整的 main 用于 GDB 调试练习。
 */

#ifdef HOST_BUILD
#include <stdio.h>

int main(void) {
    printf("=== GDB Demo ===\n");

    /* 练习 1：基本计算 */
    printf("\n--- Calculate ---\n");
    int32_t result = calculate(3, 4);
    printf("calculate(3, 4) = %ld\n", (long)result);

    /* 练习 2：数组操作 */
    printf("\n--- Array Operations ---\n");
    uint32_t data[] = {10, 25, 3, 47, 15, 8, 33};
    uint32_t data_len = sizeof(data) / sizeof(data[0]);

    uint32_t sum = array_sum(data, data_len);
    printf("array_sum = %lu\n", (unsigned long)sum);

    uint32_t max = find_max(data, data_len);
    printf("find_max = %lu\n", (unsigned long)max);

    /* 练习 3：递归 */
    printf("\n--- Recursion ---\n");
    printf("factorial(5) = %lu\n", (unsigned long)factorial(5));
    printf("fibonacci(7) = %lu\n", (unsigned long)fibonacci(7));

    /* 练习 4：结构体和指针 */
    printf("\n--- Struct & Pointer ---\n");
    struct_demo();
    pointer_demo();

    /* 练习 5：调用栈 */
    printf("\n--- Call Stack ---\n");
    func_a(5);

    printf("\nDone.\n");
    return 0;
}
#endif

/*
 * STM32 环境下的 main：
 *
 * int main(void) {
 *     // 初始化硬件
 *
 *     int32_t result = calculate(3, 4);
 *
 *     uint32_t data[] = {10, 25, 3, 47, 15, 8, 33};
 *     uint32_t sum = array_sum(data, 7);
 *     uint32_t max = find_max(data, 7);
 *
 *     uint32_t f5 = factorial(5);
 *
 *     func_a(5);
 *
 *     while (1) {
 *         // 主循环
 *     }
 * }
 */
