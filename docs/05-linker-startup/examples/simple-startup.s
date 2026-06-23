/**
 * simple-startup.s — 最小启动文件示例
 *
 * 适用于 ARM Cortex-M 系列 MCU（如 STM32F4）
 * 工具链: arm-none-eabi-gcc
 *
 * 这个文件展示了 MCU 上电后执行的第一段代码，
 * 从向量表定义到跳转到 main() 的完整流程。
 */

    .syntax unified          /* 使用统一汇编语法（ARM/Thumb 混合） */
    .cpu cortex-m4           /* 目标 CPU: Cortex-M4 */
    .thumb                   /* 使用 Thumb 指令集 */

/* ============================================================
 * 第一部分: 向量表（Vector Table）
 * ============================================================
 * 向量表必须放在 Flash 的最前面（地址 0x08000000）。
 * Cortex-M 内核上电后会自动：
 *   1. 读取 0x08000000 处的值 → 加载到 MSP（主栈指针）
 *   2. 读取 0x08000004 处的值 → 跳转执行（Reset_Handler）
 */

    .section .vectors, "a"   /* 定义 .vectors 段，"a" = allocatable */
    .align 2                 /* 4 字节对齐 */

    .global __Vectors
__Vectors:
    .word _stack_top         /* 0x00: 初始栈指针（由链接脚本定义） */
    .word Reset_Handler      /* 0x04: 复位处理函数 */
    .word NMI_Handler        /* 0x08: NMI 中断 */
    .word HardFault_Handler  /* 0x0C: 硬件错误 */
    .word MemManage_Handler  /* 0x10: 内存保护错误 */
    .word BusFault_Handler   /* 0x14: 总线错误 */
    .word UsageFault_Handler /* 0x18: 用法错误 */
    .word 0                  /* 0x1C: 保留 */
    .word 0                  /* 0x20: 保留 */
    .word 0                  /* 0x24: 保留 */
    .word 0                  /* 0x28: 保留 */
    .word SVC_Handler        /* 0x2C: 系统服务调用 */
    .word DebugMon_Handler   /* 0x30: 调试监视器 */
    .word 0                  /* 0x34: 保留 */
    .word PendSV_Handler     /* 0x38: PendSV 中断 */
    .word SysTick_Handler    /* 0x3C: SysTick 定时器中断 */
    /* 后续为外设中断，根据具体芯片添加 */

/* ============================================================
 * 第二部分: Reset_Handler — 复位处理函数
 * ============================================================
 * 这是上电后执行的第一段 C 环境初始化代码。
 *
 * 执行顺序:
 *   1. 拷贝 .data 段从 Flash 到 RAM
 *   2. 清零 .bss 段
 *   3. 调用 SystemInit（时钟配置）
 *   4. 跳转到 main()
 */

    .section .text.Reset_Handler
    .align 2
    .global Reset_Handler
    .type Reset_Handler, %function

Reset_Handler:
/* ---- 步骤 1: 拷贝 .data 段 (Flash → RAM) ---- */
/* .data 段存放已初始化的全局变量。
 * 烧录时存储在 Flash（LMA），运行时需要在 RAM（VMA）。
 * 启动时从 Flash 拷贝到 RAM。 */

    ldr r0, =_sdata         /* r0 = .data 段在 RAM 中的起始地址 */
    ldr r1, =_edata         /* r1 = .data 段在 RAM 中的结束地址 */
    ldr r2, =_ldata         /* r2 = .data 段在 Flash 中的起始地址（LMA） */

copy_data_loop:
    cmp r0, r1              /* 拷贝完了吗？(当前地址 >= 结束地址) */
    bge copy_data_done      /* 是 → 跳出循环 */
    ldr r3, [r2], #4        /* 从 Flash 读 4 字节，r2 后递增 */
    str r3, [r0], #4        /* 写入 RAM，r0 后递增 */
    b copy_data_loop        /* 继续拷贝 */

copy_data_done:

/* ---- 步骤 2: 清零 .bss 段 ---- */
/* .bss 段存放未初始化的全局变量（C 语言保证初始值为 0）。
 * 这段内存不占用 Flash 空间，启动时在 RAM 中清零即可。 */

    ldr r0, =_sbss          /* r0 = .bss 段起始地址 */
    ldr r1, =_ebss          /* r1 = .bss 段结束地址 */
    mov r2, #0              /* r2 = 0（清零用的值） */

zero_bss_loop:
    cmp r0, r1              /* 清零完了吗？ */
    bge zero_bss_done       /* 是 → 跳出循环 */
    str r2, [r0], #4        /* 写入 0，r0 后递增 */
    b zero_bss_loop         /* 继续清零 */

zero_bss_done:

/* ---- 步骤 3: 调用 SystemInit ---- */
/* SystemInit 负责配置时钟树、Flash 等待周期等。
 * 如果用户没有定义 SystemInit，使用下面的默认空实现。 */

    bl SystemInit           /* 调用系统初始化函数 */

/* ---- 步骤 4: 跳转到 main() ---- */
/* 从此进入 C 代码世界。
 * 注意: bl（带链接的跳转），main 返回后会执行下一条指令。
 * 正常情况下 main() 不应该返回。 */

    bl main                 /* 跳转到 main 函数 */

    /* 如果 main 返回（不应该发生），进入死循环 */
main_return_loop:
    b main_return_loop      /* 死循环，防止跑飞 */

    .size Reset_Handler, .-Reset_Handler

/* ============================================================
 * 第三部分: 默认中断处理函数
 * ============================================================
 * 使用 .weak 声明为弱符号。
 * 用户可以在 C 代码中定义同名函数来覆盖这些默认实现。
 * 如果用户没有定义，就使用这里的默认实现（死循环）。 */

    .weak NMI_Handler
    .thumb_set NMI_Handler, Default_Handler

    .weak HardFault_Handler
    .thumb_set HardFault_Handler, Default_Handler

    .weak MemManage_Handler
    .thumb_set MemManage_Handler, Default_Handler

    .weak BusFault_Handler
    .thumb_set BusFault_Handler, Default_Handler

    .weak UsageFault_Handler
    .thumb_set UsageFault_Handler, Default_Handler

    .weak SVC_Handler
    .thumb_set SVC_Handler, Default_Handler

    .weak DebugMon_Handler
    .thumb_set DebugMon_Handler, Default_Handler

    .weak PendSV_Handler
    .thumb_set PendSV_Handler, Default_Handler

    .weak SysTick_Handler
    .thumb_set SysTick_Handler, Default_Handler

/* ============================================================
 * 第四部分: SystemInit 默认实现（弱符号）
 * ============================================================
 * 用户可以在 C 代码中定义自己的 SystemInit 来覆盖。
 * 默认实现什么都不做，直接返回。 */

    .weak SystemInit
    .type SystemInit, %function
SystemInit:
    bx lr                   /* 直接返回 */
    .size SystemInit, .-SystemInit

/* ============================================================
 * 第五部分: Default_Handler — 默认中断处理
 * ============================================================
 * 未被覆盖的中断会进入这里，进入死循环。
 * 在调试时，可以通过查看 PC 指针确认是哪个中断触发的。 */

    .section .text.Default_Handler
    .align 2
    .global Default_Handler
    .type Default_Handler, %function

Default_Handler:
    b Default_Handler       /* 死循环 */

    .size Default_Handler, .-Default_Handler

/* ============================================================
 * 第六部分: 栈空间预留
 * ============================================================
 * 使用 .space 指令在 RAM 中预留栈空间。
 * 实际项目中，栈大小通常在链接脚本中通过符号定义。 */

    .section .stack
    .align 3
    .global _stack_top

    .equ Stack_Size, 0x400  /* 栈大小: 1024 字节 */
    .space Stack_Size       /* 预留栈空间 */
_stack_top:                 /* 栈顶地址（向高地址增长） */

/* 文件结束 */
