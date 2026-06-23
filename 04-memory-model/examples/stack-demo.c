/**
 * stack-demo.c - 栈演示
 *
 * 演示ARM Cortex-M栈的生长方向、栈帧结构和栈溢出检测。
 * 适用于主机环境和STM32目标。
 *
 * 编译(主机): gcc -std=c99 -Wall -Wextra -o stack-demo stack-demo.c
 * 编译(STM32): arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -c stack-demo.c
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>

/* ============================================================
 * 1. 栈生长方向演示
 * ============================================================ */

/**
 * show_stack_growth - 通过递归展示栈的生长方向
 *
 * ARM Cortex-M栈从高地址向低地址生长。
 * 每次递归调用, 栈指针(SP)会向低地址移动。
 */
static void show_stack_growth(int depth, uint32_t *prev_addr)
{
    uint32_t local_var = (uint32_t)depth;  /* 局部变量, 在栈上分配 */

    printf("  depth=%2d  local_var地址=%p",
           depth, (void*)&local_var);

    if (prev_addr != NULL) {
        /* 比较当前帧与上一帧的地址差 */
        ptrdiff_t diff = (char*)prev_addr - (char*)&local_var;
        printf("  (与上一帧间距: %td 字节)", diff);

        if ((uintptr_t)&local_var < (uintptr_t)prev_addr) {
            printf("  ← 栈向下增长 ✓");
        } else {
            printf("  ← 栈向上增长");
        }
    } else {
        printf("  ← 第一帧 (基准)");
    }
    printf("\n");

    if (depth < 5) {
        show_stack_growth(depth + 1, &local_var);
    }
}

/* ============================================================
 * 2. 栈帧可视化
 * ============================================================ */

/**
 * StackFrame - 栈帧结构示意
 *
 * ARM Cortex-M函数调用时栈帧内容:
 *   [低地址]
 *   - 局部变量
 *   - 保存的寄存器 (r4-r11, 如果被修改)
 *   - 参数 (如果超过4个, r0-r3传前4个)
 *   - 返回地址 (LR)
 *   - 上一帧指针 (FP)
 *   [高地址]
 */
static void visualize_frame(const char *func_name, int param1, int param2)
{
    int local_a = param1 + param2;
    int local_b = param1 * param2;
    uint8_t local_arr[8] = {0};

    printf("  [%s] 栈帧 @ %p\n", func_name, (void*)&local_a);
    printf("    local_a   = %d (地址: %p)\n", local_a, (void*)&local_a);
    printf("    local_b   = %d (地址: %p)\n", local_b, (void*)&local_b);
    printf("    local_arr 地址: %p (大小: %zu)\n",
           (void*)local_arr, sizeof(local_arr));

    /* 估算此栈帧大小 */
    ptrdiff_t frame_size = (char*)&local_a - (char*)&local_arr[sizeof(local_arr) - 1];
    printf("    栈帧估算大小: %td 字节\n",
           frame_size > 0 ? frame_size : -frame_size);
}

static void frame_caller(void)
{
    int x = 10;
    visualize_frame("frame_caller", x, 20);

    printf("  调用 visualize_frame 时, 会在栈上创建新栈帧\n");
}

/* ============================================================
 * 3. 栈溢出检测
 * ============================================================ */

#define STACK_CANARY_VALUE  0xDEADBEEF
#define STACK_FILL_PATTERN  0xCC

/**
 * fill_stack_pattern - 用特殊模式填充栈空间
 *
 * 用于检测栈的使用率。未被使用的栈空间保持填充值,
 * 被使用的栈空间会被覆盖。
 *
 * 注意: 此函数需要在main开头调用, 且仅用于演示。
 */
static void fill_stack_pattern(uint8_t *stack_area, size_t size)
{
    memset(stack_area, STACK_FILL_PATTERN, size);
}

/**
 * check_stack_high_water - 检查栈的高水位
 *
 * 从栈底向栈顶扫描, 找到第一个被覆盖的位置,
 * 计算栈使用率。
 */
static size_t check_stack_high_water(const uint8_t *stack_area, size_t size)
{
    size_t used = 0;
    for (size_t i = 0; i < size; i++) {
        if (stack_area[i] != STACK_FILL_PATTERN) {
            used = size - i;
            break;
        }
    }
    return used;
}

/**
 * recursive_with_tracking - 带栈跟踪的递归函数
 *
 * 每次递归消耗固定大小的栈空间, 用于演示栈溢出风险。
 */
static void recursive_with_tracking(int depth, int max_depth,
                                     uint8_t *stack_monitor, size_t stack_size)
{
    volatile uint8_t buffer[256];  /* 每次递归消耗256字节栈 */
    buffer[0] = (uint8_t)depth;    /* 防止编译器优化掉buffer */

    /* 检查栈使用情况 */
    size_t used = check_stack_high_water(stack_monitor, stack_size);
    printf("  depth=%2d  栈使用: %zu/%zu 字节 (%.1f%%)\n",
           depth, used, stack_size, (double)used / stack_size * 100.0);

    if (depth < max_depth) {
        recursive_with_tracking(depth + 1, max_depth, stack_monitor, stack_size);
    }
}

/* ============================================================
 * 4. 栈保护字 (Stack Canary) 演示
 * ============================================================ */

/**
 * StackGuard - 栈保护字机制
 *
 * 在栈底部放置哨兵值, 定期检查是否被溢出覆盖。
 */
static uint32_t stack_guard = STACK_CANARY_VALUE;

static void check_stack_guard(void)
{
    if (stack_guard != STACK_CANARY_VALUE) {
        printf("  !! 栈溢出检测到! 保护字被覆盖 (0x%08X)\n",
               (unsigned)stack_guard);
        stack_guard = STACK_CANARY_VALUE;  /* 恢复 */
    } else {
        printf("  栈保护字完好 (0x%08X)\n", (unsigned)stack_guard);
    }
}

/* ============================================================
 * main
 * ============================================================ */

int main(void)
{
    printf("========================================\n");
    printf("  栈演示 - stack-demo.c\n");
    printf("========================================\n");

    /* 1. 栈生长方向 */
    printf("\n--- 1. 栈生长方向 ---\n");
    show_stack_growth(0, NULL);

    /* 2. 栈帧可视化 */
    printf("\n--- 2. 栈帧可视化 ---\n");
    frame_caller();

    /* 3. 栈保护字 */
    printf("\n--- 3. 栈保护字检测 ---\n");
    check_stack_guard();

    /* 4. 栈使用跟踪 (小规模递归, 安全) */
    printf("\n--- 4. 栈使用跟踪 (5层递归, 每层256字节) ---\n");
    uint8_t stack_area[4096];  /* 预留4KB栈监控区域 */
    fill_stack_pattern(stack_area, sizeof(stack_area));
    recursive_with_tracking(0, 4, stack_area, sizeof(stack_area));

    size_t final_used = check_stack_high_water(stack_area, sizeof(stack_area));
    printf("\n  最终栈使用: %zu/%zu 字节\n", final_used, sizeof(stack_area));

    /* 再次检查保护字 */
    check_stack_guard();

    printf("\n========================================\n");
    printf("  注意: 嵌入式系统中栈大小在启动文件中固定\n");
    printf("  STM32典型栈大小: 512B - 4KB\n");
    printf("  使用 arm-none-eabi-size 查看实际使用量\n");
    printf("========================================\n");

    return 0;
}
