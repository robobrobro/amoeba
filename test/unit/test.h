#ifndef TEST_H
#define TEST_H

#include <stdio.h>
#include <stdlib.h>

static void test_fini(void *arg)
{
    char *errmsg = arg;

    if (*errmsg != '\0') {
        printf("failed\n%s\n", errmsg);
        abort();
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

#define DEFINE_TEST(_name) \
    static void _name(void) __attribute__((constructor)); \
    static void _name(void) { \
        char errmsg[1024] __attribute__((__cleanup__(test_fini))) = {}; \
        (void) errmsg; \
        printf("%-70s", __FUNCTION__); \
        fflush(stdout);

#endif  /* TEST_H */
