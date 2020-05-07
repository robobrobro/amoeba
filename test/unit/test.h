#ifndef TEST_H
#define TEST_H

#include <stdio.h>

#define DEFINE_TEST(_name) \
    static void _name(void) __attribute__((constructor)); \
    static void _name(void) { \
        printf("%s... \n", __FUNCTION__);

#endif  /* TEST_H */
