#include "amoeba.h"

#include "test.h"
#include <errno.h>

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

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, NULL, 0) == 0);
    // TODO amoeba_get
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_one_byte)
    struct amoeba *am = NULL;
    uint8_t val;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    // TODO amoeba_get
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_two_bytes)
    struct amoeba *am = NULL;
    uint16_t val;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    // TODO amoeba_get
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_four_bytes)
    struct amoeba *am = NULL;
    uint32_t val;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    // TODO amoeba_get
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_eight_bytes)
    struct amoeba *am = NULL;
    uint64_t val;

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    // TODO amoeba_get
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_more_than_eight_bytes)
    struct amoeba *am = NULL;
    uint8_t val[1024];

    ASSERT(amoeba_alloc(&am) == 0);
    ASSERT(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    // TODO amoeba_get
    amoeba_free(am);
}

int main(void)
{
    return 0;
}
