/**
 * @file static-usage.c
 * @brief static关键字用法示例
 *
 * 本文件演示static关键字在嵌入式C语言中的各种用法，
 * 包括static局部变量、static全局变量和static函数。
 *
 * 编译命令 (Cortex-M3):
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -Wall -Wextra -c static-usage.c -o static-usage.o
 */

#include <stdint.h>

/* ============================================================
 * 1. static局部变量 — 保持函数调用间的状态
 * ============================================================ */

/**
 * @brief 调用计数器
 *
 * static局部变量count在第一次调用时初始化为0，
 * 之后每次调用都保持上一次的值。
 * 存放在.data段（有初始值），而非栈上。
 */
uint32_t get_call_count(void) {
    static uint32_t count = 0;
    count++;
    return count;
}

/**
 * @brief 计算运行平均值
 *
 * 使用static局部变量保存累加和与采样次数，
 * 每次调用返回当前的平均值。
 *
 * @param new_sample 新的采样值
 * @return 当前的运行平均值
 */
uint32_t running_average(uint32_t new_sample) {
    static uint32_t sum = 0;
    static uint32_t count = 0;

    sum += new_sample;
    count++;

    return sum / count;
}

/**
 * @brief 简单超时检测
 *
 * 使用static局部变量记录上次调用的时间戳，
 * 判断是否超时。
 *
 * @param current_time 当前时间戳
 * @param timeout_ms 超时时间(毫秒)
 * @return 1表示超时，0表示未超时
 */
uint32_t is_timeout(uint32_t current_time, uint32_t timeout_ms) {
    static uint32_t last_time = 0;
    uint32_t elapsed;

    if (current_time < last_time) {
        /* 时间戳溢出（回绕） */
        elapsed = (0xFFFFFFFF - last_time) + current_time + 1;
    } else {
        elapsed = current_time - last_time;
    }

    if (elapsed >= timeout_ms) {
        last_time = current_time;
        return 1;
    }
    return 0;
}

/* ============================================================
 * 2. static全局变量 — 文件作用域（内部链接）
 * ============================================================ */

/**
 * 模块内部状态变量 — 只在本文件可见
 *
 * 即使其他文件使用extern声明，也无法访问这些变量。
 * 这实现了模块的信息隐藏。
 */
static uint32_t module_state = 0;
static uint32_t error_count = 0;
static uint32_t total_bytes_processed = 0;

/**
 * 模拟硬件寄存器指针（static文件作用域）
 * 其他文件无法直接访问这些寄存器指针
 */
static volatile uint32_t* const UART1_SR = (volatile uint32_t*)0x40013800;
static volatile uint32_t* const UART1_DR = (volatile uint32_t*)0x40013804;
static volatile uint32_t* const UART1_CR1 = (volatile uint32_t*)0x4001380C;

/* 模块配置 — 只读且仅文件内可见 */
static const uint32_t MODULE_VERSION = 0x0100;  /* v1.0 */
static const uint32_t MAX_RETRY_COUNT = 3;

/* ============================================================
 * 3. static函数 — 内部链接
 * ============================================================ */

/**
 * @brief 内部辅助函数：使能UART时钟
 *
 * 声明为static，只在本文件内可调用。
 * 其他文件即使使用extern声明也无法链接到此函数。
 */
static void uart_enable_clock(void) {
    /* 模拟：使能USART1时钟 */
    /* RCC->APB2ENR |= RCC_APB2ENR_USART1EN; */
    module_state |= (1U << 0);  /* 标记时钟已使能 */
}

/**
 * @brief 内部辅助函数：配置UART波特率
 * @param baudrate 波特率值
 */
static void uart_set_baudrate(uint32_t baudrate) {
    /* 模拟：计算并设置波特率寄存器 */
    /* USART1->BRR = SystemCoreClock / baudrate; */
    (void)baudrate;
    module_state |= (1U << 1);  /* 标记波特率已配置 */
}

/**
 * @brief 内部辅助函数：等待发送完成
 * @return 0表示成功，1表示超时
 */
static uint32_t uart_wait_tx_complete(void) {
    uint32_t timeout = 10000;
    /* 模拟：等待TXE标志 */
    while (timeout > 0) {
        /* if (*UART1_SR & (1U << 7)) break;  // TXE */
        timeout--;
    }
    if (timeout == 0) {
        error_count++;
        return 1;  /* 超时 */
    }
    return 0;
}

/**
 * @brief 内部辅助函数：检查模块是否已初始化
 * @return 1表示已初始化，0表示未初始化
 */
static uint32_t is_initialized(void) {
    return (module_state & 0x03U) == 0x03U;
}

/* ============================================================
 * 4. 对外接口函数（非static）
 * ============================================================ */

/**
 * @brief 初始化UART模块
 *
 * 对外接口，内部调用static辅助函数完成初始化。
 * 外部代码不需要知道内部实现细节。
 *
 * @param baudrate 波特率
 * @return 0表示成功
 */
uint32_t uart_init(uint32_t baudrate) {
    uart_enable_clock();
    uart_set_baudrate(baudrate);

    /* 模拟：使能UART */
    /* *UART1_CR1 = (1U << 13) | (1U << 3) | (1U << 2); */
    module_state |= (1U << 2);

    return 0;
}

/**
 * @brief 发送单个字节
 * @param data 要发送的数据
 * @return 0表示成功，1表示失败
 */
uint32_t uart_send_byte(uint8_t data) {
    if (!is_initialized()) {
        error_count++;
        return 1;
    }

    /* 模拟：写入数据寄存器 */
    /* *UART1_DR = data; */
    (void)data;
    total_bytes_processed++;

    return uart_wait_tx_complete();
}

/**
 * @brief 发送字符串
 * @param str 要发送的字符串
 * @return 0表示成功
 */
uint32_t uart_send_string(const char* str) {
    uint32_t i = 0;
    while (str[i] != '\0') {
        if (uart_send_byte((uint8_t)str[i]) != 0) {
            return 1;
        }
        i++;
    }
    return 0;
}

/**
 * @brief 获取模块状态信息
 * @param[out] errors 错误计数
 * @param[out] bytes 已处理字节数
 * @param[out] version 模块版本
 */
void uart_get_status(uint32_t* errors, uint32_t* bytes, uint32_t* version) {
    if (errors != (void*)0) {
        *errors = error_count;
    }
    if (bytes != (void*)0) {
        *bytes = total_bytes_processed;
    }
    if (version != (void*)0) {
        *version = MODULE_VERSION;
    }
}

/**
 * @brief 复位模块状态
 */
void uart_reset(void) {
    module_state = 0;
    error_count = 0;
    total_bytes_processed = 0;
}

/* ============================================================
 * 5. 综合示例：使用static实现环形缓冲区
 * ============================================================ */

#define RING_BUFFER_SIZE 64U

/** 环形缓冲区 — static文件作用域 */
static uint8_t ring_buffer[RING_BUFFER_SIZE];
static volatile uint32_t ring_head = 0;  /* 写入位置 */
static volatile uint32_t ring_tail = 0;  /* 读取位置 */
static uint32_t ring_overflow_count = 0;

/**
 * @brief 向环形缓冲区写入一个字节
 * @param data 要写入的数据
 * @return 0表示成功，1表示缓冲区满
 */
uint32_t ring_buffer_write(uint8_t data) {
    uint32_t next_head = (ring_head + 1) % RING_BUFFER_SIZE;
    if (next_head == ring_tail) {
        ring_overflow_count++;
        return 1;  /* 缓冲区满 */
    }
    ring_buffer[ring_head] = data;
    ring_head = next_head;
    return 0;
}

/**
 * @brief 从环形缓冲区读取一个字节
 * @param[out] data 读取的数据
 * @return 0表示成功，1表示缓冲区空
 */
uint32_t ring_buffer_read(uint8_t* data) {
    if (ring_head == ring_tail) {
        return 1;  /* 缓冲区空 */
    }
    *data = ring_buffer[ring_tail];
    ring_tail = (ring_tail + 1) % RING_BUFFER_SIZE;
    return 0;
}

/**
 * @brief 获取缓冲区中的数据量
 * @return 当前缓冲区中的字节数
 */
uint32_t ring_buffer_count(void) {
    if (ring_head >= ring_tail) {
        return ring_head - ring_tail;
    }
    return RING_BUFFER_SIZE - ring_tail + ring_head;
}

/**
 * @brief 获取溢出计数
 * @return 溢出次数
 */
uint32_t ring_buffer_get_overflow_count(void) {
    return ring_overflow_count;
}
