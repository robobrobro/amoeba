#include "amoeba.h"

#include "test.h"
#include <assert.h>
#include <errno.h>

DEFINE_TEST(test_amoeba_add_null_am)
    uint32_t val;
    assert(amoeba_add(NULL, 42, &val, sizeof(val)) == EINVAL);
}

DEFINE_TEST(test_amoeba_add_invalid_id)
    struct amoeba *am = NULL;
    uint32_t val;

    assert(amoeba_alloc(&am) == 0);
    assert(amoeba_add(&am, 0xFFFF, &val, sizeof(val)) == EINVAL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_null_val)
    struct amoeba *am = NULL;

    assert(amoeba_alloc(&am) == 0);
    assert(amoeba_add(&am, 42, NULL, 4) == EINVAL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_uint32_t)
    struct amoeba *am = NULL;
    uint32_t val;

    assert(amoeba_alloc(&am) == 0);
    assert(amoeba_add(&am, 42, &val, sizeof(val)) == 0);
    amoeba_free(am);
}

int main(void)
{
    return 0;
}
