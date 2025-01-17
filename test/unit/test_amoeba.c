#include "amoeba.h"
#include "crc32.h"

#include "test.h"
#include <errno.h>
#include <string.h>

DEFINE_TEST(test_amoeba_alloc_null_am)
    ASSERT_EQ(amoeba_alloc(NULL), EINVAL);
}

DEFINE_TEST(test_amoeba_add_null_am)
    uint32_t val;
    ASSERT_EQ(amoeba_add(NULL, 42, &val, sizeof(val)), EINVAL);
}

DEFINE_TEST(test_amoeba_add_invalid_id)
    struct amoeba *am = NULL;
    uint32_t val;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, 0xFFFF, &val, sizeof(val)), EINVAL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_null_val)
    struct amoeba *am = NULL;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, 42, NULL, 4), EINVAL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_two_zero_bytes)
    struct amoeba *am = NULL;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, 42, NULL, 0), 0);
    ASSERT_EQ(amoeba_add(&am, 43, NULL, 0), 0);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), 0);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, 0);
    ASSERT_EQ(amoeba_get(am, 43, &data, &sz), 0);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, 0);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_one_byte_del_one_byte)
    struct amoeba *am = NULL;
    uint8_t val = 71;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), 0);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), 0);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    ASSERT_EQ(amoeba_del(&am, 42), 0);
    data = NULL;
    sz = 0;
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), ENOENT);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, 0);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_two_two_bytes_del_both)
    struct amoeba *am = NULL;
    uint16_t id1 = 42, val1 = 1234;
    uint16_t id2 = 43, val2 = 5678;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, id1, &val1, sizeof(val1)), 0);
    ASSERT_EQ(amoeba_get(am, id1, &data, &sz), 0);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val1));
    ASSERT_EQ_MEM(data, &val1, sz);
    ASSERT_EQ(amoeba_add(&am, id2, &val2, sizeof(val2)), 0);
    ASSERT_EQ(amoeba_get(am, id2, &data, &sz), 0);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val2));
    ASSERT_EQ_MEM(data, &val2, sz);
    ASSERT_EQ(amoeba_del(&am, id1), 0);
    data = NULL;
    sz = 0;
    ASSERT_EQ(amoeba_get(am, id1, &data, &sz), ENOENT);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, 0);
    ASSERT_EQ(amoeba_del(&am, id2), 0);
    ASSERT_EQ(amoeba_get(am, id2, &data, &sz), ENOENT);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, 0);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_four_bytes)
    struct amoeba *am = NULL;
    uint32_t val = 0xdeadbeef;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), 0);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), 0);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_eight_bytes)
    struct amoeba *am = NULL;
    uint64_t val = 0x1deadbeefdad;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), 0);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), 0);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_small_varlen)
    struct amoeba *am = NULL;
    uint8_t val[128];
    memset(val, 69, sizeof(val));
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), 0);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), 0);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_medium_varlen)
    struct amoeba *am = NULL;
    uint8_t val[1024];
    memset(val, 42, sizeof(val));
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), 0);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), 0);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_large_varlen)
    struct amoeba *am = NULL;
    uint8_t val[0x20000];
    memset(val, 42, sizeof(val));
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), 0);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), 0);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_get_null_am)
    ASSERT_EQ(amoeba_get(NULL, 42, NULL, NULL), EINVAL);
}

DEFINE_TEST(test_amoeba_get_invalid_id)
    struct amoeba *am = NULL;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_get(am, 0xFFFF, NULL, NULL), EINVAL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_del_null_am)
    ASSERT_EQ(amoeba_del(NULL, 42), EINVAL);
}

DEFINE_TEST(test_amoeba_del_invalid_id)
    struct amoeba *am = NULL;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_del(&am, 0xFFFF), EINVAL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_del_nonexistent_item)
    struct amoeba *am = NULL;

    ASSERT_EQ(amoeba_alloc(&am), 0);
    ASSERT_EQ(amoeba_del(&am, 42), ENOENT);
    amoeba_free(am);
}

DEFINE_TEST(test_crc32_with_zero_init_crc)
    uint8_t buf[] = { 0x1, 0x2, 0x3, 0x4 };
    ASSERT_EQ_UINT32(crc32(0, (void *)buf, sizeof(buf)), 0xb63cfbcd);
}

int main(void)
{
    return 0;
}
