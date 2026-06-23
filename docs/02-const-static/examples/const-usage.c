/**
 * @file const-usage.c
 * @brief const关键字用法示例
 *
 * 本文件演示const关键字在嵌入式C语言中的各种用法，
 * 包括const变量、const指针、函数参数保护和const volatile组合。
 *
 * 编译命令 (Cortex-M3):
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -Wall -Wextra -c const-usage.c -o const-usage.o
 *
 * 查看const变量存放位置:
 *   arm-none-eabi-nm const-usage.o | grep rodata
 */

#include <stdint.h>

/* ============================================================
 * 1. const变量 vs #define宏
 * ============================================================ */

/* #define宏 — 预处理器文本替换，无类型信息 */
#define BUFFER_SIZE_DEF 256

/* const变量 — 有类型，有作用域，存放在.rodata段 */
static const uint32_t BUFFER_SIZE_CONST = 256;

/* 查找表 — 典型的const应用，存放在Flash中 */
static const uint16_t sin_table[16] = {
    0,   4096,  7936, 11008, 13056, 13824, 13056, 11008,
    7936,  4096,     0, -4096, -7936,-11008,-13056,-13824
};

/**
 * @brief 通过索引查询正弦值
 * @param angle_index 0~15的角度索引
 * @return 对应的正弦近似值
 */
uint16_t sin_lookup(uint32_t angle_index) {
    if (angle_index >= 16) {
        return 0;
    }
    return sin_table[angle_index];
}

/**
 * @brief 使用const查找表计算CRC-8 (简化版)
 *
 * 查找表存放在Flash中，不占用SRAM
 */
static const uint8_t crc8_table[16] = {
    0x00, 0x07, 0x0E, 0x09, 0x1C, 0x1B, 0x12, 0x15,
    0x38, 0x3F, 0x36, 0x31, 0x24, 0x23, 0x2A, 0x2D
};

uint8_t crc8_nibble(uint8_t data) {
    return crc8_table[data & 0x0F];
}

/* ============================================================
 * 2. const指针的三种形式
 * ============================================================ */

static uint8_t data_buffer[4] = {0x01, 0x02, 0x03, 0x04};

/**
 * @brief 演示指向常量的指针 (const T*)
 *
 * 指针可以修改指向，但不能通过指针修改数据。
 * 适用于：函数参数中保护输入数据不被修改。
 */
void demo_pointer_to_const(void) {
    const uint8_t* ptr = data_buffer;

    /* ptr[0] = 0xFF;  // ❌ 编译错误：assignment of read-only location */
    ptr = (const uint8_t*)0;  /* ✅ 指针本身可以修改 */
    (void)ptr;
}

/**
 * @brief 演示常量指针 (T* const)
 *
 * 指针本身不可修改，但可以通过指针修改数据。
 * 适用于：固定地址的硬件寄存器指针。
 */
void demo_const_pointer(void) {
    uint8_t* const ptr = data_buffer;

    ptr[0] = 0xFF;  /* ✅ 数据可以修改 */
    /* ptr = (uint8_t*)0;  // ❌ 编译错误：assignment of read-only variable */
    (void)ptr;
}

/**
 * @brief 演示两者兼具 (const T* const)
 *
 * 指针和数据都不可修改。
 * 适用于：只读硬件寄存器的固定地址访问。
 */
void demo_const_pointer_to_const(void) {
    const uint8_t* const ptr = data_buffer;

    /* ptr[0] = 0xFF;  // ❌ 编译错误：数据不可修改 */
    /* ptr = (const uint8_t*)0;  // ❌ 编译错误：指针不可修改 */
    (void)ptr;
}

/* ============================================================
 * 3. const在函数参数中的应用
 * ============================================================ */

/**
 * @brief 复制字符串，保证源字符串不被修改
 * @param dest 目标缓冲区
 * @param src 源字符串（只读）
 * @param max_len 最大复制长度
 * @return 实际复制的字符数
 *
 * const保证函数内部不会意外修改src指向的数据。
 */
uint32_t copy_string(char* dest, const char* src, uint32_t max_len) {
    uint32_t i = 0;
    if (dest == (void*)0 || src == (void*)0 || max_len == 0) {
        return 0;
    }
    while (i < max_len - 1 && src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
    return i;
}

/**
 * @brief 计算字符串长度（演示const参数保护）
 * @param str 只读字符串
 * @return 字符串长度
 */
uint32_t string_length(const char* str) {
    uint32_t len = 0;
    while (str[len] != '\0') {
        len++;
    }
    return len;
}

/**
 * @brief 比较两个只读缓冲区
 * @param a 缓冲区A
 * @param b 缓冲区B
 * @param len 比较长度
 * @return 0表示相等，非0表示不等
 */
int32_t compare_buffers(const uint8_t* a, const uint8_t* b, uint32_t len) {
    for (uint32_t i = 0; i < len; i++) {
        if (a[i] != b[i]) {
            return (int32_t)(a[i] - b[i]);
        }
    }
    return 0;
}

/* ============================================================
 * 4. const与volatile的组合
 * ============================================================ */

/**
 * 模拟STM32 ADC数据寄存器（只读硬件寄存器）
 *
 * const volatile的含义：
 * - volatile: 每次访问都从硬件读取，不使用缓存值
 * - const: 软件不能写入此地址（只读寄存器）
 * - const指针: 寄存器地址本身固定不变
 */
static const volatile uint32_t* const ADC1_DR = (const volatile uint32_t*)0x4001204C;

/**
 * 模拟STM32 GPIO输入数据寄存器（只读）
 */
static const volatile uint32_t* const GPIOA_IDR = (const volatile uint32_t*)0x40010808;

/**
 * @brief 读取ADC数据寄存器
 *
 * 编译器会：
 * 1. 每次都从地址0x4001204C读取（volatile）
 * 2. 不会生成写入该地址的代码（const）
 */
uint32_t read_adc_data(void) {
    return *ADC1_DR;
}

/**
 * @brief 读取GPIO输入状态
 *
 * 每次调用都会从硬件读取最新值，不会使用缓存。
 */
uint32_t read_gpio_input(void) {
    return *GPIOA_IDR;
}

/**
 * @brief 检查GPIO引脚是否为高电平
 * @param pin 引脚号 (0-15)
 * @return 1表示高电平，0表示低电平
 */
uint32_t gpio_pin_is_high(uint8_t pin) {
    return (*GPIOA_IDR >> pin) & 1U;
}

/* ============================================================
 * 5. 综合示例：const配置表
 * ============================================================ */

/** 串口配置结构体 */
typedef struct {
    uint32_t baudrate;
    uint8_t  databits;   /* 5, 6, 7, 8 */
    uint8_t  stopbits;   /* 1, 2 */
    uint8_t  parity;     /* 0=none, 1=odd, 2=even */
} uart_config_t;

/** 串口配置表 — 存放在Flash (.rodata段) */
static const uart_config_t uart_configs[3] = {
    {115200, 8, 1, 0},  /* UART1: 115200 8N1 */
    {9600,   8, 1, 0},  /* UART2: 9600 8N1 */
    {38400,  8, 1, 0},  /* UART3: 38400 8N1 */
};

/**
 * @brief 获取串口配置（只读）
 * @param uart_id 串口ID (0-2)
 * @return 配置指针，无效ID返回NULL
 */
const uart_config_t* get_uart_config(uint32_t uart_id) {
    if (uart_id >= 3) {
        return (const uart_config_t*)0;
    }
    return &uart_configs[uart_id];
}
