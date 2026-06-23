/**
 * inline-vs-macro.c — inline 函数与宏的对比
 *
 * 本文件对比 inline 函数和 #define 宏在嵌入式中的使用。
 * 编译命令:
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O2 -S inline-vs-macro.c -o inline_O2.s
 *
 * 对比汇编输出，观察两者生成的代码是否相同。
 */

#include <stdint.h>

/* ============================================================
 * 方式 1: #define 宏
 * ============================================================
 * 优点: 无函数调用开销，无类型限制
 * 缺点: 无类型检查，调试困难，可能有副作用
 */
#define SQUARE_MACRO(x)    ((x) * (x))
#define MIN_MACRO(a, b)    ((a) < (b) ? (a) : (b))
#define MAX_MACRO(a, b)    ((a) > (b) ? (a) : (b))
#define CLAMP_MACRO(x, lo, hi)  MIN_MACRO(MAX_MACRO(x, lo), hi)

/* ============================================================
 * 方式 2: static inline 函数
 * ============================================================
 * 优点: 有类型检查，调试方便，无副作用问题
 * 缺点: 需要指定类型（C99 不支持泛型）
 */
static inline uint32_t square_inline(uint32_t x) {
    return x * x;
}

static inline uint32_t min_inline(uint32_t a, uint32_t b) {
    return (a < b) ? a : b;
}

static inline uint32_t max_inline(uint32_t a, uint32_t b) {
    return (a > b) ? a : b;
}

static inline uint32_t clamp_inline(uint32_t x, uint32_t lo, uint32_t hi) {
    return min_inline(max_inline(x, lo), hi);
}

/* ============================================================
 * 测试函数: 使用宏
 * ============================================================ */
uint32_t test_macro(uint32_t a, uint32_t b) {
    uint32_t sq = SQUARE_MACRO(a);
    uint32_t mn = MIN_MACRO(a, b);
    uint32_t mx = MAX_MACRO(a, b);
    uint32_t cl = CLAMP_MACRO(a, 10, 100);
    return sq + mn + mx + cl;
}

/* ============================================================
 * 测试函数: 使用 inline
 * ============================================================ */
uint32_t test_inline(uint32_t a, uint32_t b) {
    uint32_t sq = square_inline(a);
    uint32_t mn = min_inline(a, b);
    uint32_t mx = max_inline(a, b);
    uint32_t cl = clamp_inline(a, 10, 100);
    return sq + mn + mx + cl;
}

/* ============================================================
 * 宏的副作用问题演示
 * ============================================================
 * 宏参数被展开多次，如果有副作用（如 i++），会出错。
 */

/* 宏版本 — 有副作用 bug */
#define SQUARE_BAD(x)  ((x) * (x))

uint32_t macro_side_effect(void) {
    uint32_t i = 5;
    uint32_t result = SQUARE_BAD(i++);
    /* 展开为: ((i++) * (i++))
     * i 被自增两次！结果是未定义行为 (UB)
     * 可能得到 30 (5*6) 或 25 (5*5) 或其他值
     */
    return result;
}

/* inline 版本 — 正确 */
static inline uint32_t square_good(uint32_t x) {
    return x * x;
}

uint32_t inline_no_side_effect(void) {
    uint32_t i = 5;
    uint32_t result = square_good(i++);
    /* 参数只在调用时求值一次: i++ 返回 5，然后 i 变为 6
     * result = 5 * 5 = 25（确定的）
     */
    return result;
}

/* ============================================================
 * 嵌入式实用示例: GPIO 位操作
 * ============================================================
 * 在嵌入式中，inline 函数比宏更适合做类型安全的寄存器操作。
 */

/* 寄存器定义 */
#define GPIOC_ODR  (*(volatile uint32_t *)0x4001100C)

/* 宏版本 */
#define LED_ON_MACRO(pin)    (GPIOC_ODR |= (1U << (pin)))
#define LED_OFF_MACRO(pin)   (GPIOC_ODR &= ~(1U << (pin)))
#define LED_TOGGLE_MACRO(pin) (GPIOC_ODR ^= (1U << (pin)))

/* inline 版本 */
static inline void led_on(uint32_t pin) {
    GPIOC_ODR |= (1U << pin);
}

static inline void led_off(uint32_t pin) {
    GPIOC_ODR &= ~(1U << pin);
}

static inline void led_toggle(uint32_t pin) {
    GPIOC_ODR ^= (1U << pin);
}

/* 使用示例 */
void blink_macro(void) {
    LED_ON_MACRO(13);
    for (volatile uint32_t i = 0; i < 100000; i++) {}
    LED_OFF_MACRO(13);
}

void blink_inline(void) {
    led_on(13);
    for (volatile uint32_t i = 0; i < 100000; i++) {}
    led_off(13);
}

/* ============================================================
 * inline 与宏的对比总结:
 *
 * 特性              | #define 宏      | static inline
 * ------------------|-----------------|----------------
 * 类型检查          | 无              | 有
 * 调试              | 困难            | 方便
 * 副作用            | 可能有 bug      | 安全
 * 代码生成          | 文本替换        | 编译器内联
 * 泛型支持          | 支持            | C99 不支持
 * 嵌入式推荐        | 简单宏/寄存器地址| 复杂逻辑/位操作
 * ============================================================ */
