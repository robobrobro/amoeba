#ifndef TEST_H
#define TEST_H

#include <stdio.h>
#include <stdlib.h>

static void test_fini(void *arg)
{
    char *errmsg = arg;

    if (*errmsg != '\0') {
        printf("failed\n%s\n", errmsg);
        exit(1);
    }

    printf("passed\n");
}

#define ASSERT(_expr) { \
    char *filename = __FILE__; \
    int lineno = __LINE__; \
    if (!(_expr)) { \
        snprintf(errmsg, sizeof(errmsg), "%s:%d: assertion \"%s\" failed", filename, lineno, #_expr); \
        return; \
    } \
}

#define ASSERT_EQ_WITH_FMT(_expr1, _expr2, _type, _fmt) { \
    char *filename = __FILE__; \
    int lineno = __LINE__; \
    _type _val1 = (_type)(_expr1); \
    _type _val2 = (_type)(_expr2); \
    if (_val1 != _val2) { \
        snprintf(errmsg, sizeof(errmsg), "%s:%d: assertion \"%s == %s\" failed: " _fmt " != " _fmt, filename, lineno, #_expr1, #_expr2, _val1, _val2); \
        return; \
    } \
}

#define ASSERT_EQ(_expr1, _expr2) ASSERT_EQ_WITH_FMT(_expr1, _expr2, int, "%d")
#define ASSERT_EQ_INT ASSERT_EQ
#define ASSERT_EQ_SIZET(_expr1, _expr2) ASSERT_EQ_WITH_FMT(_expr1, _expr2, size_t, "%zu")
#define ASSERT_EQ_UINT32(_expr1, _expr2) ASSERT_EQ_WITH_FMT(_expr1, _expr2, uint32_t, "%u")

#define ASSERT_EQ_MEM(_addr1, _addr2, _len) { \
    char *filename = __FILE__; \
    int lineno = __LINE__; \
    for (size_t i = 0; i < _len; i++) { \
        uint8_t *pb1 = (uint8_t*)((uintptr_t)(_addr1) + i); \
        uint8_t *pb2 = (uint8_t*)((uintptr_t)(_addr2) + i); \
        if (*pb1 != *pb2) { \
            snprintf(errmsg, sizeof(errmsg), "%s:%d: assertion \"%s == %s\" failed: byte %zu: %02x != %02x", \
                     filename, lineno, #_addr1, #_addr2, i, *pb1, *pb2); \
            return; \
        } \
    } \
}

#define DEFINE_TEST(_name) \
    static void _name(void) __attribute__((constructor)); \
    static void _name(void) { \
        char errmsg[1024] __attribute__((__cleanup__(test_fini))) = {}; \
        (void) errmsg; \
        printf("%-70s", __FUNCTION__); \
        fflush(stdout);

#define COLS 16
static inline void hexdump(void *data, size_t len)
{
    size_t i;
    char addr[19];

    int sz = snprintf(addr, sizeof(addr), "%p", data);
    for (int j = 0; j < sz; j++)
        printf(" ");
    printf("  ");
    for (i = 0; i < COLS; i++)
        printf("%02zx ", i);
    printf("\n");
    for (int j = 0; j < sz; j++)
        printf("-");
    printf("--");
    for (i = 0; i < COLS; i++)
        printf("---");
    printf("\n");

    for (i = 0; i < len; i++) {
        if (i % COLS == 0)
            printf("%p  ", (void *)((uintptr_t)data + i));
        printf("%02x", *((uint8_t *)((uintptr_t)data + i)));
        if ((i + 1) % COLS == 0)
            printf("\n");
        else
            printf(" ");
    }

    if (i % COLS != 0)
        printf("\n");
}

#endif  /* TEST_H */
