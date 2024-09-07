#include "amoeba.h"

#include "test.h"
#include <errno.h>
#include <string.h>

DEFINE_TEST(test_amoeba_alloc_null_am)
    ASSERT(amoeba_alloc(NULL) == EINVAL);
}

DEFINE_TEST(test_amoeba_add_null_am)
    uint32_t val;
    ASSERT(amoeba_add(NULL, 42, &val, sizeof(val)) == EINVAL);
}

DEFINE_TEST(test_amoeba_add_invalid_id)
    struct amoeba *am = NULL;
    uint32_t val;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 0xFFFF, &val, sizeof(val)) == EINVAL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_null_val)
    struct amoeba *am = NULL;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, NULL, 4) == EINVAL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_zero_bytes)
    struct amoeba *am = NULL;
    void *data = NULL;
    size_t sz = 0;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, NULL, 0) == 0);
    ASSERT(amoeba_get(am, 42, &data, &sz) == 0);
    ASSERT(data == NULL);
    ASSERT(sz == 0);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_one_byte)
    struct amoeba *am = NULL;
    uint8_t val = 71;
    void *data = NULL;
    size_t sz = 0;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    ASSERT(amoeba_get(am, 42, &data, &sz) == 0);
    ASSERT(data != NULL);
    ASSERT(sz == sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_two_bytes)
    struct amoeba *am = NULL;
    uint16_t val = 1234;
    void *data = NULL;
    size_t sz = 0;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    ASSERT(amoeba_get(am, 42, &data, &sz) == 0);
    ASSERT(data != NULL);
    ASSERT(sz == sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_four_bytes)
    struct amoeba *am = NULL;
    uint32_t val = 0xdeadbeef;
    void *data = NULL;
    size_t sz = 0;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    ASSERT(amoeba_get(am, 42, &data, &sz) == 0);
    ASSERT(data != NULL);
    ASSERT(sz == sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_eight_bytes)
    struct amoeba *am = NULL;
    uint64_t val = 0x1deadbeefdad;
    void *data = NULL;
    size_t sz = 0;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    ASSERT(amoeba_get(am, 42, &data, &sz) == 0);
    ASSERT(data != NULL);
    ASSERT(sz == sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_small_varlen)
    struct amoeba *am = NULL;
    uint8_t val[128];
    memset(val, 42, sizeof(val));
    void *data = NULL;
    size_t sz = 0;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    ASSERT(amoeba_get(am, 42, &data, &sz) == 0);
    ASSERT(data != NULL);
    ASSERT(sz == sizeof(val));
    ASSERT_EQ_MEM(data, val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_medium_varlen)
    struct amoeba *am = NULL;
    uint8_t val[1024];
    memset(val, 42, sizeof(val));
    void *data = NULL;
    size_t sz = 0;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    ASSERT(amoeba_get(am, 42, &data, &sz) == 0);
    ASSERT(data != NULL);
    ASSERT(sz == sizeof(val));
    ASSERT_EQ_MEM(data, val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_large_varlen)
    struct amoeba *am = NULL;
    uint8_t val[0x20000];
    memset(val, 42, sizeof(val));
    void *data = NULL;
    size_t sz = 0;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    ASSERT(amoeba_get(am, 42, &data, &sz) == 0);
    ASSERT(data != NULL);
    ASSERT(sz == sizeof(val));
    ASSERT_EQ_MEM(data, val, sz);
    amoeba_free(am);
}

int main(void)
{
    return 0;
}
