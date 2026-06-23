/**
 * segfault-debug.c —— 崩溃调试示例
 *
 * 本文件演示嵌入式中常见的崩溃场景及调试方法：
 *   1. 段错误（Segfault / HardFault）
 *   2. 栈溢出检测
 *   3. 野指针检测
 *   4. HardFault Handler 实现
 *
 * 编译：
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -std=c99 -O0 -g segfault-debug.c -o segfault-debug.elf
 *
 * C99 标准，适用于 arm-none-eabi-gcc
 */

#include <stdint.h>
#include <stddef.h>  /* for NULL */

/* ========================================================================
 * 第一部分：段错误（Segfault）示例
 *
 * 在 Cortex-M 上，访问非法地址不会产生 POSIX 意义上的 segfault，
 * 而是触发 HardFault 异常。效果相同：程序崩溃。
 * ======================================================================== */

/**
 * @brief 段错误示例 1：写入 NULL 指针
 *
 * 地址 0x00000000 在 Cortex-M 上是有效的（Flash 起始地址），
 * 但通常不应该通过 NULL 指针写入。
 *
 * 在 MPU 保护的系统中，地址 0 通常是禁区，写入会触发 MemManage Fault。
 */
void segfault_null_pointer(void) {
    /* 危险：解引用 NULL 指针 */
    /* 在 PC 上会触发 SIGSEGV，在 STM32 上可能触发 HardFault */
    /*
    volatile uint32_t *ptr = (volatile uint32_t *)0x00000000;
    *ptr = 42;  // 写入地址 0 → 崩溃
    */
}

/**
 * @brief 段错误示例 2：访问未映射的外设地址
 *
 * 如果外设时钟未使能，访问其寄存器可能触发 HardFault。
 * 例如：访问 USART2 的寄存器，但 USART2 的时钟没有开启。
 */
void segfault_unmapped_peripheral(void) {
    /* 假设 USART2 时钟未使能（RCC_APB1ENR 的 bit17 = 0） */
    /* 访问 USART2 寄存器可能触发总线错误 */
    /*
    volatile uint32_t *usart2_sr = (volatile uint32_t *)0x40004400;
    uint32_t val = *usart2_sr;  // 如果时钟未开 → HardFault
    */
}

/**
 * @brief 安全的指针访问模式
 *
 * 在访问指针前进行有效性检查。
 */
typedef enum {
    MEM_REGION_FLASH    = 0,  /* 0x08000000 - 0x080FFFFF */
    MEM_REGION_SRAM     = 1,  /* 0x20000000 - 0x2000FFFF */
    MEM_REGION_PERIPH   = 2,  /* 0x40000000 - 0x5FFFFFFF */
    MEM_REGION_INVALID  = 3,
} mem_region_t;

/**
 * @brief 检查地址是否在有效内存区域内
 * @param addr 要检查的地址
 * @return 内存区域类型
 *
 * 这是一个简化版本，实际项目中需要根据具体芯片的内存映射调整。
 */
mem_region_t check_address(uint32_t addr) {
    if (addr >= 0x08000000 && addr <= 0x080FFFFF) {
        return MEM_REGION_FLASH;
    }
    if (addr >= 0x20000000 && addr <= 0x2000FFFF) {
        return MEM_REGION_SRAM;
    }
    if (addr >= 0x40000000 && addr <= 0x5FFFFFFF) {
        return MEM_REGION_PERIPH;
    }
    return MEM_REGION_INVALID;
}

/* ========================================================================
 * 第二部分：栈溢出检测
 * ======================================================================== */

/* 栈涂色检测法 */

#define STACK_CANARY_PATTERN  0xDEADBEEF
#define STACK_GUARD_WORDS     64  /* 底部 64 个字（256 字节）作为哨兵 */

/* 链接脚本中定义的符号 */
extern uint32_t _estack;     /* 栈顶地址 */
extern uint32_t _sstack;     /* 栈底地址（可选） */

/**
 * @brief 初始化栈哨兵区域
 *
 * 在启动代码中调用，用特殊模式填充栈的底部区域。
 * 如果运行中栈溢出，哨兵值会被覆盖，可以检测到。
 */
void init_stack_guard(void) {
    volatile uint32_t *sp;
    __asm__ volatile ("mov %0, sp" : "=r"(sp));

    /* 从当前栈指针向下填充哨兵值 */
    volatile uint32_t *guard = sp - STACK_GUARD_WORDS;
    for (uint32_t i = 0; i < STACK_GUARD_WORDS; i++) {
        guard[i] = STACK_CANARY_PATTERN;
    }
}

/**
 * @brief 检查栈是否溢出
 * @return 0 = 正常, >0 = 被覆盖的字节数
 *
 * 定期调用此函数检查栈使用情况。
 */
uint32_t check_stack_overflow(void) {
    volatile uint32_t *sp;
    __asm__ volatile ("mov %0, sp" : "=r"(sp));

    volatile uint32_t *guard = sp - STACK_GUARD_WORDS;
    uint32_t overwritten = 0;

    for (uint32_t i = 0; i < STACK_GUARD_WORDS; i++) {
        if (guard[i] != STACK_CANARY_PATTERN) {
            overwritten = (STACK_GUARD_WORDS - i) * 4;
            break;
        }
    }

    return overwritten;
}

/**
 * @brief 获取当前栈使用量
 * @return 已使用的栈字节数
 *
 * 通过比较栈顶和当前栈指针来估算。
 */
uint32_t get_stack_usage(void) {
    volatile uint32_t *sp;
    __asm__ volatile ("mov %0, sp" : "=r"(sp));

    return (uint32_t)&_estack - (uint32_t)sp;
}

/**
 * @brief 递归函数演示栈溢出风险
 * @param depth 当前递归深度
 *
 * 每次递归调用都会消耗栈空间。
 * 如果递归太深，最终会溢出。
 *
 * 安全使用：限制最大递归深度。
 */
uint32_t recursive_safe(uint32_t depth) {
    /* 安全措施：限制最大递归深度 */
    if (depth > 100) {
        return depth;  /* 停止递归 */
    }
    return recursive_safe(depth + 1);
}

/**
 * @brief 危险的递归函数（无深度限制）
 *
 * 这个函数会导致栈溢出！仅用于演示。
 * 实际项目中，递归函数必须有终止条件和深度限制。
 */
uint32_t recursive_unsafe(uint32_t depth) {
    /* 危险：没有深度限制！ */
    /* 在栈空间有限的嵌入式系统中，这会很快溢出 */
    /* uint32_t big_array[256];  // 每次递归消耗 1KB 栈空间 */
    return recursive_unsafe(depth + 1);  /* 无限递归 */
}

/* ========================================================================
 * 第三部分：野指针检测
 * ======================================================================== */

/**
 * @brief 野指针场景 1：返回局部变量的地址
 *
 * 局部变量在函数返回后失效，返回其地址是未定义行为。
 * 编译器通常会给出警告（-Wall）。
 */
uint32_t *dangling_ptr_local(void) {
    uint32_t local_var = 42;
    return &local_var;  /* 危险！local_var 在函数返回后失效 */
}

/**
 * @brief 野指针场景 2：使用未初始化的指针
 *
 * 未初始化的指针值是随机的，可能指向任意地址。
 */
void dangling_ptr_uninit(void) {
    /* uint32_t *ptr;      // 未初始化，值随机 */
    /* *ptr = 42;          // 写入随机地址 → HardFault */
}

/**
 * @brief 野指针场景 3：指针算术越界
 *
 * 指针运算超出数组边界。
 */
void dangling_ptr_out_of_bounds(void) {
    uint8_t buf[8];
    uint8_t *ptr = buf;

    /* 合法：buf[0] 到 buf[7] */
    ptr[0] = 0xAA;

    /* 危险：越界访问 */
    /* ptr[100] = 0xBB;  // 写入未知地址 */
}

/**
 * @brief 安全的指针使用模式
 *
 * 最佳实践：
 *   1. 声明时初始化为 NULL
 *   2. 使用前检查有效性
 *   3. 释放后置 NULL
 *   4. 使用断言守卫
 */
#define my_assert(expr) \
    do { \
        if (!(expr)) { \
            while (1) { /* 停机 */ } \
        } \
    } while (0)

typedef struct {
    uint32_t data[16];
    uint32_t length;
} buffer_t;

static buffer_t static_buffer;
static uint8_t buffer_in_use = 0;

buffer_t *allocate_buffer(void) {
    if (buffer_in_use) {
        return NULL;  /* 已被占用 */
    }
    buffer_in_use = 1;
    static_buffer.length = 0;
    return &static_buffer;
}

void release_buffer(buffer_t *buf) {
    if (buf != NULL) {
        buf->length = 0;
        buffer_in_use = 0;
    }
}

void safe_pointer_demo(void) {
    buffer_t *buf = NULL;  /* 1. 初始化为 NULL */

    buf = allocate_buffer();
    if (buf == NULL) {     /* 2. 使用前检查 */
        return;
    }

    my_assert(buf->length == 0);  /* 3. 断言守卫 */

    buf->data[0] = 0x42;
    buf->length = 1;

    release_buffer(buf);
    buf = NULL;            /* 4. 释放后置 NULL */
}

/* ========================================================================
 * 第四部分：HardFault Handler
 * ======================================================================== */

/**
 * @brief HardFault 处理函数
 *
 * 当 Cortex-M 触发 HardFault 时，硬件会自动：
 *   1. 将 xPSR, PC, LR, R12, R3, R2, R1, R0 压入当前栈
 *   2. 跳转到 HardFault_Handler
 *
 * 我们可以从栈帧中提取崩溃时的寄存器状态。
 *
 * 使用方法：
 *   1. 程序崩溃后，GDB 连接目标
 *   2. 查看 pc_reg 的值 → 崩溃时执行的指令
 *   3. 查看 lr_reg 的值 → 调用者地址
 *   4. 查看 cfsr 的值 → 故障类型
 */
void HardFault_Handler(void) {
    /* 获取当前栈指针 */
    volatile uint32_t *stack_frame;
    __asm__ volatile (
        "tst lr, #4\n"        /* 测试 EXC_RETURN 的 bit2 */
        "ite eq\n"
        "mrseq %0, msp\n"    /* 如果 bit2=0，使用 MSP */
        "mrsne %0, psp\n"    /* 如果 bit2=1，使用 PSP */
        : "=r"(stack_frame)
    );

    /* 从栈帧中提取寄存器值 */
    volatile uint32_t r0_reg   = stack_frame[0];  /* R0 */
    volatile uint32_t r1_reg   = stack_frame[1];  /* R1 */
    volatile uint32_t r2_reg   = stack_frame[2];  /* R2 */
    volatile uint32_t r3_reg   = stack_frame[3];  /* R3 */
    volatile uint32_t r12_reg  = stack_frame[4];  /* R12 */
    volatile uint32_t lr_reg   = stack_frame[5];  /* LR (返回地址) */
    volatile uint32_t pc_reg   = stack_frame[6];  /* PC (崩溃位置) */
    volatile uint32_t xpsr_reg = stack_frame[7];  /* xPSR */

    /* 读取故障状态寄存器 */
    volatile uint32_t cfsr  = *(volatile uint32_t *)0xE000ED28;
    volatile uint32_t hfsr  = *(volatile uint32_t *)0xE000ED2C;
    volatile uint32_t dfsr  = *(volatile uint32_t *)0xE000ED30;
    volatile uint32_t mmfar = *(volatile uint32_t *)0xE000ED34;
    volatile uint32_t bfar  = *(volatile uint32_t *)0xE000ED38;
    volatile uint32_t afsr  = *(volatile uint32_t *)0xE000ED3C;

    /* 避免未使用警告 */
    (void)r0_reg;  (void)r1_reg;  (void)r2_reg;  (void)r3_reg;
    (void)r12_reg; (void)lr_reg;  (void)pc_reg;  (void)xpsr_reg;
    (void)cfsr;    (void)hfsr;    (void)dfsr;
    (void)mmfar;   (void)bfar;    (void)afsr;

    /*
     * 调试步骤：
     *   1. 程序停在这里后，用 GDB 连接
     *   2. 查看 pc_reg → 崩溃指令的地址
     *   3. 在 GDB 中执行: info line *pc_reg → 查看对应的源码行
     *   4. 查看 cfsr → 判断故障类型
     *   5. 如果 cfsr 的 DACCVIOL 位置 1，查看 bfar → 访问了哪个非法地址
     *
     * CFSR 常见位域：
     *   bit 0  (IACCVIOL)  : 指令访问违规
     *   bit 1  (DACCVIOL)  : 数据访问违规（最常见的崩溃原因）
     *   bit 7  (MMARVALID) : MMFAR 寄存器有效
     *   bit 8  (IBUSERR)   : 指令总线错误
     *   bit 9  (PRECISERR) : 精确数据总线错误
     *   bit 15 (BFARVALID) : BFAR 寄存器有效
     *   bit 16 (UNDEFINSTR): 未定义指令
     *   bit 25 (DIVBYZERO) : 除零错误
     */

    /* 停机等待调试器 */
    while (1) {
        /* 可以在这里闪烁 LED 指示 HardFault */
    }
}

/**
 * @brief MemManage Fault 处理函数（可选）
 *
 * 如果启用了 MPU，访问违规会触发 MemManage Fault。
 */
void MemManage_Handler(void) {
    volatile uint32_t cfsr = *(volatile uint32_t *)0xE000ED28;
    volatile uint32_t mmfar = *(volatile uint32_t *)0xE000ED34;

    (void)cfsr;
    (void)mmfar;

    while (1) {
        /* 停机 */
    }
}

/**
 * @brief BusFault 处理函数（可选）
 */
void BusFault_Handler(void) {
    volatile uint32_t cfsr = *(volatile uint32_t *)0xE000ED28;
    volatile uint32_t bfar = *(volatile uint32_t *)0xE000ED38;

    (void)cfsr;
    (void)bfar;

    while (1) {
        /* 停机 */
    }
}

/**
 * @brief UsageFault 处理函数（可选）
 */
void UsageFault_Handler(void) {
    volatile uint32_t cfsr = *(volatile uint32_t *)0xE000ED28;

    (void)cfsr;

    while (1) {
        /* 停机 */
    }
}

/* ========================================================================
 * 第五部分：调试辅助工具
 * ======================================================================== */

/**
 * @brief 故障状态寄存器解析工具
 * @param cfsr CFSR 寄存器值
 *
 * 在 GDB 中调用：print decode_cfsr(cfsr)
 */
const char *decode_cfsr(uint32_t cfsr) {
    if (cfsr & (1 << 0))  return "IACCVIOL: Instruction access violation";
    if (cfsr & (1 << 1))  return "DACCVIOL: Data access violation (check pointer!)";
    if (cfsr & (1 << 3))  return "MUNSTKERR: MemManage fault on unstacking";
    if (cfsr & (1 << 4))  return "MSTKERR: MemManage fault on stacking (stack overflow?)";
    if (cfsr & (1 << 7))  return "MMARVALID: MemManage address valid (check MMFAR)";
    if (cfsr & (1 << 8))  return "IBUSERR: Instruction bus error";
    if (cfsr & (1 << 9))  return "PRECISERR: Precise data bus error";
    if (cfsr & (1 << 10)) return "IMPRECISERR: Imprecise data bus error";
    if (cfsr & (1 << 15)) return "BFARVALID: BusFault address valid (check BFAR)";
    if (cfsr & (1 << 16)) return "UNDEFINSTR: Undefined instruction";
    if (cfsr & (1 << 17)) return "INVSTATE: Invalid state (Thumb bit?)";
    if (cfsr & (1 << 18)) return "INVPC: Invalid PC load";
    if (cfsr & (1 << 19)) return "NOCP: No coprocessor";
    if (cfsr & (1 << 24)) return "UNALIGNED: Unaligned access";
    if (cfsr & (1 << 25)) return "DIVBYZERO: Division by zero";
    return "Unknown fault";
}

/*
 * 在 GDB 中使用 decode_cfsr 的示例：
 *
 *   (gdb) break HardFault_Handler
 *   (gdb) continue
 *   ... 程序崩溃进入 HardFault ...
 *   (gdb) print decode_cfsr(cfsr)
 *   $1 = "DACCVIOL: Data access violation (check pointer!)"
 *   (gdb) print/x bfar
 *   $2 = 0x0
 *   → 结论：写入了 NULL 指针！
 */
