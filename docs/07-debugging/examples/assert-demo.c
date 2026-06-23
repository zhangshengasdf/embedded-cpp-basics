/**
 * assert-demo.c —— 断言（Assert）使用演示
 *
 * 本文件演示：
 *   1. 标准 assert 的基本用法
 *   2. 自定义断言失败处理函数
 *   3. 生产环境中的断言策略
 *   4. 自定义 my_assert 宏
 *
 * 编译（带调试信息）：
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -g assert-demo.c -o assert-demo.elf
 *
 * 编译（禁用 assert）：
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -g -DNDEBUG assert-demo.c -o assert-demo-noassert.elf
 *
 * C99 标准，适用于 arm-none-eabi-gcc
 */

#include <stdint.h>
#include <stddef.h>  /* for NULL */

/* ========================================================================
 * 第一部分：标准 assert 用法
 * ======================================================================== */

/*
 * 在 PC 环境下可以 #include <assert.h> 使用标准 assert。
 * 在嵌入式裸机环境下，标准 assert 依赖 abort() 和 stderr，
 * 通常需要自己实现或使用自定义版本。
 *
 * 此处我们演示自定义实现，更适合嵌入式使用。
 */

/* ========================================================================
 * 第二部分：自定义断言处理
 * ======================================================================== */

/**
 * @brief 断言失败处理函数
 * @param file  发生断言失败的源文件名
 * @param line  发生断言失败的行号
 *
 * 在嵌入式中，常见的处理方式：
 *   1. 打印错误信息（通过 UART 或调试器）
 *   2. 停机等待调试器连接
 *   3. 记录错误到非易失存储
 *   4. 系统复位
 */
void assert_failed(const char *file, uint32_t line) {
    /* 实际项目中，这里可以：
     * - 通过 UART 打印: printf("Assert failed: %s:%lu\n", file, line);
     * - 闪烁 LED 指示错误
     * - 将错误信息写入备份寄存器或 Flash
     */
    (void)file;  /* 避免未使用参数警告 */
    (void)line;

    /* 停机等待调试器 */
    while (1) {
        /* 调试器连接后，可以查看 file 和 line 的值来定位问题 */
    }
}

/**
 * @brief 自定义 assert 宏
 *
 * 使用 do { ... } while (0) 包装，确保在 if/else 中行为正确。
 * 只在调试模式下启用（未定义 NDEBUG 时）。
 */
#ifndef NDEBUG
  #define my_assert(expr) \
      do { \
          if (!(expr)) { \
              assert_failed(__FILE__, __LINE__); \
          } \
      } while (0)
#else
  /* 生产环境：assert 变成空操作，零开销 */
  #define my_assert(expr) ((void)0)
#endif

/* ========================================================================
 * 第三部分：使用示例
 * ======================================================================== */

/**
 * @brief 设置 PWM 占空比
 * @param duty 占空比（0-100）
 *
 * 使用 assert 确保参数在有效范围内。
 * 如果传入 101，assert 会立刻报告错误，而不是悄悄写入非法值。
 */
void set_pwm_duty(uint8_t duty) {
    my_assert(duty <= 100);  /* 占空比不能超过 100% */

    /* 模拟写入 PWM 寄存器 */
    volatile uint32_t *pwm_reg = (volatile uint32_t *)0x40000000;
    *pwm_reg = (uint32_t)duty;
}

/**
 * @brief 处理接收到的数据
 * @param buf 数据缓冲区指针
 * @param len 数据长度
 *
 * 使用 assert 检查指针有效性。
 */
void process_data(const uint8_t *buf, uint32_t len) {
    my_assert(buf != NULL);  /* 缓冲区指针不能为空 */
    my_assert(len > 0);      /* 长度必须大于 0 */

    /* 处理数据 */
    for (uint32_t i = 0; i < len; i++) {
        (void)buf[i];  /* 模拟处理 */
    }
}

/**
 * @brief 除法运算（经典 assert 使用场景）
 * @param a 被除数
 * @param b 除数
 * @return 商
 *
 * 除数为 0 是最常见的运行时错误之一。
 * assert 在开发阶段就能捕获这个问题。
 */
int32_t safe_divide(int32_t a, int32_t b) {
    my_assert(b != 0);  /* 除数不能为 0 */
    return a / b;
}

/**
 * @brief 断言检查数组边界
 * @param arr 数组指针
 * @param size 数组大小
 * @param index 访问索引
 * @return 元素值
 */
uint32_t array_get(const uint32_t *arr, uint32_t size, uint32_t index) {
    my_assert(arr != NULL);
    my_assert(index < size);  /* 索引不能越界 */
    return arr[index];
}

/* ========================================================================
 * 第四部分：生产环境策略演示
 * ======================================================================== */

/**
 * @brief 生产环境的错误处理策略
 *
 * 生产环境不能用 assert 停机，需要更温和的处理：
 *   - 返回错误码
 *   - 记录日志
 *   - 尝试恢复
 */

/* 错误码定义 */
typedef enum {
    ERR_OK = 0,
    ERR_INVALID_PARAM,
    ERR_NULL_POINTER,
    ERR_OUT_OF_RANGE,
} error_t;

/**
 * @brief 生产环境版本的 PWM 设置
 * @param duty 占空比（0-100）
 * @return 错误码
 *
 * 不停机，返回错误码让调用者决定如何处理。
 */
error_t set_pwm_duty_safe(uint8_t duty) {
    if (duty > 100) {
        /* 生产环境：记录错误并返回错误码 */
        return ERR_OUT_OF_RANGE;
    }

    volatile uint32_t *pwm_reg = (volatile uint32_t *)0x40000000;
    *pwm_reg = (uint32_t)duty;
    return ERR_OK;
}

/**
 * @brief 生产环境版本的数据处理
 * @param buf 数据缓冲区
 * @param len 数据长度
 * @return 错误码
 */
error_t process_data_safe(const uint8_t *buf, uint32_t len) {
    if (buf == NULL) {
        return ERR_NULL_POINTER;
    }
    if (len == 0) {
        return ERR_INVALID_PARAM;
    }

    for (uint32_t i = 0; i < len; i++) {
        (void)buf[i];
    }
    return ERR_OK;
}

/* ========================================================================
 * 主函数（演示用）
 * ======================================================================== */

/*
 * 注意：在裸机环境下没有标准 main()，
 * 这里提供一个伪 main 用于演示逻辑。
 * 实际 STM32 项目中由启动代码调用 main()。
 */

#ifdef HOST_BUILD
/* 仅在 PC 编译测试时使用 */
#include <stdio.h>

int main(void) {
    printf("=== Assert Demo ===\n");

    /* 正常调用 */
    set_pwm_duty(50);
    printf("set_pwm_duty(50) - OK\n");

    /* 这会触发 assert */
    printf("set_pwm_duty(150) - will trigger assert...\n");
    set_pwm_duty(150);  /* 占空比 > 100，触发断言 */

    /* 不会执行到这里 */
    printf("This line will never be reached.\n");

    return 0;
}
#endif

/*
 * 在 STM32 环境下的 main：
 *
 * int main(void) {
 *     // 初始化
 *     set_pwm_duty(50);   // OK
 *     set_pwm_duty(150);  // 触发 assert，停机
 *
 *     while (1) {
 *         // 主循环
 *     }
 * }
 */
