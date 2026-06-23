#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>
#include <stdint.h>

// 断言宏 - 如果条件失败,打印错误信息并返回-1
#define TEST_ASSERT(expr) \
    do { \
        if (!(expr)) { \
            printf("FAILED: %s at %s:%d\n", #expr, __FILE__, __LINE__); \
            return -1; \
        } \
    } while (0)

// 测试运行宏 - 运行测试函数并打印结果
#define TEST_RUN(name) \
    do { \
        printf("Running: %s...\n", #name); \
        if (name() == 0) { \
            printf("PASSED: %s\n\n", #name); \
        } else { \
            printf("FAILED: %s\n\n", #name); \
        } \
    } while (0)

#endif // TEST_FRAMEWORK_H