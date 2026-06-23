/**
 * @file  atomic-demo.c
 * @brief C11 原子操作完整演示
 *
 * 演示 <stdatomic.h> 中的原子类型和操作，包括:
 *   1. atomic_int 的基本使用
 *   2. atomic_fetch_add / atomic_fetch_sub
 *   3. atomic_load / atomic_store
 *   4. 比较并交换 (CAS) 操作
 *
 * 编译(主机): gcc -std=c11 -Wall -Wextra -o atomic-demo atomic-demo.c
 * 编译(STM32): arm-none-eabi-gcc -std=c11 -Wall -Wextra -mcpu=cortex-m3 -mthumb -O2 -c atomic-demo.c
 */

#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>

/* 尝试使用 C11 <stdatomic.h>，如果不支持则使用 GCC 内置函数 */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#include <stdatomic.h>
#define HAVE_STDATOMIC 1
#else
#define HAVE_STDATOMIC 0
#endif


/* ============================================================
 * 1. 原子类型声明
 * ============================================================ */

#if HAVE_STDATOMIC

/* C11 标准原子类型 */
static atomic_int counter = ATOMIC_VAR_INIT(0);
static atomic_int balance = ATOMIC_VAR_INIT(1000);
static atomic_flag spinlock = ATOMIC_FLAG_INIT;

#else

/* GCC 内置函数的兼容实现 */
static volatile int counter = 0;
static volatile int balance = 1000;
static volatile int spinlock_flag = 0;

/* 兼容宏 */
static inline int atomic_fetch_add_compat(volatile int *ptr, int val) {
    return __sync_fetch_and_add(ptr, val);
}

static inline int atomic_fetch_sub_compat(volatile int *ptr, int val) {
    return __sync_fetch_and_sub(ptr, val);
}

static inline int atomic_load_compat(const volatile int *ptr) {
    return __sync_add_and_fetch((volatile int *)ptr, 0);
}

static inline void atomic_store_compat(volatile int *ptr, int val) {
    *ptr = val;
    __sync_synchronize();
}

static inline int atomic_cas_compat(volatile int *ptr, int expected, int desired) {
    return __sync_bool_compare_and_swap(ptr, expected, desired);
}

#endif


/* ============================================================
 * 2. 原子递增演示
 * ============================================================ */

/**
 * demonstrate_fetch_add - 演示 atomic_fetch_add
 *
 * atomic_fetch_add 原子地将值加到变量上，返回加之前的值。
 * 在中断环境下，多个 ISR 和主循环可以安全地同时递增。
 */
static void demonstrate_fetch_add(void)
{
    printf("=== atomic_fetch_add 演示 ===\n\n");

    /* 重置计数器 */
#if HAVE_STDATOMIC
    atomic_store(&counter, 0);
#else
    atomic_store_compat(&counter, 0);
#endif

    printf("初始值: %d\n", 0);

    /* 模拟多个"上下文"递增计数器 */
    for (int i = 0; i < 10; i++) {
#if HAVE_STDATOMIC
        int prev = atomic_fetch_add(&counter, 1);
#else
        int prev = atomic_fetch_add_compat(&counter, 1);
#endif
        printf("  第 %2d 次递增: 之前 = %d, 之后 = %d\n", i + 1, prev, prev + 1);
    }

#if HAVE_STDATOMIC
    printf("最终值: %d (期望: 10)\n\n", atomic_load(&counter));
#else
    printf("最终值: %d (期望: 10)\n\n", atomic_load_compat(&counter));
#endif
}


/* ============================================================
 * 3. 原子加载/存储演示
 * ============================================================ */

/**
 * demonstrate_load_store - 演示 atomic_load / atomic_store
 *
 * atomic_load: 原子读取，保证返回最新值
 * atomic_store: 原子写入，保证立即对其他"上下文"可见
 */
static void demonstrate_load_store(void)
{
    printf("=== atomic_load / atomic_store 演示 ===\n\n");

    /* 模拟"生产者-消费者"模式 */
    int data[5] = {10, 20, 30, 40, 50};

    for (int i = 0; i < 5; i++) {
        /* 生产者: 先写数据，再更新计数器 */
#if HAVE_STDATOMIC
        atomic_store(&counter, data[i]);
        int consumed = atomic_load(&counter);
#else
        atomic_store_compat(&counter, data[i]);
        int consumed = atomic_load_compat(&counter);
#endif
        printf("  生产: %d → 消费: %d %s\n",
               data[i], consumed,
               (consumed == data[i]) ? "(正确)" : "(错误!)");
    }

    printf("\n");
}


/* ============================================================
 * 4. 比较并交换 (CAS) 演示
 * ============================================================ */

/**
 * demonstrate_cas - 演示原子比较并交换
 *
 * CAS (Compare-And-Swap) 是无锁编程的核心操作:
 *   如果 *ptr == expected，则设为 desired，返回 true
 *   否则将 *ptr 的值写入 expected，返回 false
 */
static void demonstrate_cas(void)
{
    printf("=== 比较并交换 (CAS) 演示 ===\n\n");

    /* 场景 1: 成功的 CAS */
#if HAVE_STDATOMIC
    atomic_store(&balance, 1000);
    int expected = 1000;
    bool success = atomic_compare_exchange_strong(&balance, &expected, 500);
    printf("场景 1 (成功): balance=%d, expected=%d → %s\n",
           1000, 1000, success ? "CAS成功, balance变为500" : "CAS失败");
    printf("  balance = %d (期望: 500)\n", atomic_load(&balance));

    /* 场景 2: 失败的 CAS */
    atomic_store(&balance, 1000);
    expected = 999;  /* 预期值不匹配 */
    success = atomic_compare_exchange_strong(&balance, &expected, 500);
    printf("\n场景 2 (失败): balance=%d, expected=%d → %s\n",
           1000, 999, success ? "CAS成功" : "CAS失败");
    printf("  balance = %d (未改变)\n", atomic_load(&balance));
    printf("  expected 被更新为: %d (balance 的当前值)\n", expected);
#else
    atomic_store_compat(&balance, 1000);
    int expected = 1000;
    int success = atomic_cas_compat(&balance, expected, 500);
    printf("场景 1 (成功): balance=%d, expected=%d → %s\n",
           1000, 1000, success ? "CAS成功, balance变为500" : "CAS失败");
    printf("  balance = %d (期望: 500)\n", atomic_load_compat(&balance));

    atomic_store_compat(&balance, 1000);
    expected = 999;
    success = atomic_cas_compat(&balance, expected, 500);
    printf("\n场景 2 (失败): balance=%d, expected=%d → %s\n",
           1000, 999, success ? "CAS成功" : "CAS失败");
    printf("  balance = %d (未改变)\n", atomic_load_compat(&balance));
#endif

    /* 场景 3: 用 CAS 实现原子"取款" */
    printf("\n场景 3 (原子取款):\n");
#if HAVE_STDATOMIC
    atomic_store(&balance, 1000);
    int withdraw = 300;
    int current;
    do {
        current = atomic_load(&balance);
        if (current < withdraw) {
            printf("  余额不足! balance=%d, 取款=%d\n", current, withdraw);
            break;
        }
    } while (!atomic_compare_exchange_weak(&balance, &current, current - withdraw));
    printf("  取款后 balance = %d (期望: 700)\n", atomic_load(&balance));
#else
    atomic_store_compat(&balance, 1000);
    int current = atomic_load_compat(&balance);
    int withdraw = 300;
    if (current >= withdraw) {
        while (!atomic_cas_compat(&balance, current, current - withdraw)) {
            current = atomic_load_compat(&balance);
            if (current < withdraw) break;
        }
    }
    printf("  取款后 balance = %d (期望: 700)\n", atomic_load_compat(&balance));
#endif

    printf("\n");
}


/* ============================================================
 * 5. 自旋锁演示
 * ============================================================ */

#if HAVE_STDATOMIC
static inline void spinlock_acquire(void) {
    while (atomic_flag_test_and_set(&spinlock)) {
        /* 自旋等待 */
    }
}

static inline void spinlock_release(void) {
    atomic_flag_clear(&spinlock);
}
#endif

/**
 * demonstrate_spinlock - 演示基于 atomic_flag 的自旋锁
 *
 * 在嵌入式中，自旋锁适用于多核系统或保护极短的临界区。
 * 单核 MCU 上通常用关中断代替。
 */
static void demonstrate_spinlock(void)
{
    printf("=== 自旋锁演示 (atomic_flag) ===\n\n");

#if HAVE_STDATOMIC
    atomic_store(&counter, 0);

    /* 模拟: 在锁保护下安全递增 */
    for (int i = 0; i < 5; i++) {
        spinlock_acquire();
        /* 临界区开始 */
        int val = atomic_load(&counter);
        val += 10;
        atomic_store(&counter, val);
        /* 临界区结束 */
        spinlock_release();
        printf("  第 %d 次: counter = %d\n", i + 1, atomic_load(&counter));
    }

    printf("  最终 counter = %d (期望: 50)\n\n", atomic_load(&counter));
#else
    atomic_store_compat(&counter, 0);
    for (int i = 0; i < 5; i++) {
        /* 简单的关中断模拟 */
        int val = atomic_load_compat(&counter);
        val += 10;
        atomic_store_compat(&counter, val);
        printf("  第 %d 次: counter = %d\n", i + 1, atomic_load_compat(&counter));
    }
    printf("  最终 counter = %d (期望: 50)\n\n", atomic_load_compat(&counter));
#endif
}


/* ============================================================
 * 6. 原子操作 vs 非原子操作对比
 * ============================================================ */

/**
 * demonstrate_race_condition - 演示竞态条件
 *
 * 展示在没有原子保护的情况下，读-改-写操作可能丢失更新。
 */
static void demonstrate_race_condition(void)
{
    printf("=== 竞态条件演示 ===\n\n");

    /* 非原子版本 */
    volatile int unsafe_counter = 0;

    /* 模拟: 假设中断在读取和写回之间修改了 counter */
    unsafe_counter = 0;
    printf("非原子版本 (模拟竞态):\n");
    for (int i = 0; i < 5; i++) {
        /* 正常流程: 读取 → 加 1 → 写回 */
        int temp = unsafe_counter;
        /* 模拟中断: 在读取和写回之间修改 */
        if (i == 2) {
            unsafe_counter = 0;  /* ISR 重置了 counter */
            printf("  [模拟中断] counter 被重置为 0\n");
        }
        unsafe_counter = temp + 1;  /* 写回旧值 + 1，覆盖了 ISR 的修改 */
        printf("  第 %d 次: counter = %d\n", i + 1, unsafe_counter);
    }
    printf("  结果: counter = %d (可能丢失更新!)\n\n", unsafe_counter);

    /* 原子版本 */
#if HAVE_STDATOMIC
    atomic_store(&counter, 0);
    printf("原子版本:\n");
    for (int i = 0; i < 5; i++) {
        atomic_fetch_add(&counter, 1);
        printf("  第 %d 次: counter = %d\n", i + 1, atomic_load(&counter));
    }
    printf("  结果: counter = %d (保证正确)\n\n", atomic_load(&counter));
#else
    atomic_store_compat(&counter, 0);
    printf("原子版本:\n");
    for (int i = 0; i < 5; i++) {
        atomic_fetch_add_compat(&counter, 1);
        printf("  第 %d 次: counter = %d\n", i + 1, atomic_load_compat(&counter));
    }
    printf("  结果: counter = %d (保证正确)\n\n", atomic_load_compat(&counter));
#endif
}


/* ============================================================
 * 7. 主函数
 * ============================================================ */

int main(void)
{
    printf("========================================\n");
    printf("  C11 原子操作演示 - atomic-demo.c\n");
    printf("========================================\n\n");

#if HAVE_STDATOMIC
    printf("编译器支持: C11 <stdatomic.h>\n\n");
#else
    printf("编译器不支持 <stdatomic.h>，使用 GCC 内置函数替代\n\n");
#endif

    demonstrate_fetch_add();
    demonstrate_load_store();
    demonstrate_cas();
    demonstrate_spinlock();
    demonstrate_race_condition();

    printf("========================================\n");
    printf("  所有演示完成\n");
    printf("========================================\n");

    return 0;
}
