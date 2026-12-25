#include "amoeba.h"
#include "crc32.h"
#include "header.h"

#include "test.h"
#include <errno.h>
#include <string.h>

// Linked in place of realloc (see test/unit/meson.build); fails when asked to
void *__real_realloc(void *ptr, size_t size);
static int realloc_fails;
void *__wrap_realloc(void *ptr, size_t size)
{
    return realloc_fails ? NULL : __real_realloc(ptr, size);
}

DEFINE_TEST(test_amoeba_alloc_null_am)
    ASSERT_EQ(amoeba_alloc(NULL), AMOEBA_ERR_ARG);
}

DEFINE_TEST(test_amoeba_add_null_am)
    uint32_t val;
    ASSERT_EQ(amoeba_add(NULL, 42, &val, sizeof(val)), AMOEBA_ERR_ARG);
}

DEFINE_TEST(test_amoeba_add_invalid_id)
    struct amoeba *am = NULL;
    uint32_t val;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 0xFFFF, &val, sizeof(val)), AMOEBA_ERR_ARG);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_id_boundary)
    struct amoeba *am = NULL;
    uint8_t val = 71, val0 = 1;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);

    // largest ID that fits in a tag is accepted and retrievable
    ASSERT_EQ(amoeba_add(&am, 0x1FFF, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 0x1FFF, &data, &sz), AMOEBA_OK);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);

    // IDs that don't fit are rejected rather than truncated onto another ID
    ASSERT_EQ(amoeba_add(&am, 0x2000, &val0, sizeof(val0)), AMOEBA_ERR_ARG);
    ASSERT_EQ(amoeba_add(&am, 0xFFF8, &val0, sizeof(val0)), AMOEBA_ERR_ARG);
    ASSERT_EQ(amoeba_get(am, 0x2000, NULL, NULL), AMOEBA_ERR_ARG);
    ASSERT_EQ(amoeba_get(am, 0xFFF8, NULL, NULL), AMOEBA_ERR_ARG);
    ASSERT_EQ(amoeba_del(&am, 0x2000), AMOEBA_ERR_ARG);
    ASSERT_EQ(amoeba_del(&am, 0xFFF8), AMOEBA_ERR_ARG);

    // the rejected adds did not create an item under ID 0
    ASSERT_EQ(amoeba_get(am, 0, NULL, NULL), AMOEBA_ERR_DNE);

    // the largest ID can be deleted
    ASSERT_EQ(amoeba_del(&am, 0x1FFF), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 0x1FFF, NULL, NULL), AMOEBA_ERR_DNE);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_value_sizes_keep_exact_length)
    // extra = bytes stored beyond the value itself: none for the fixed-width
    // types (0, 1, 2, 4 and 8 bytes), a length prefix for everything else.
    // In particular, sizes 3, 5, 6 and 7 must not be padded.
    static const struct { size_t size, extra; } cases[] = {
        {0, 0}, {1, 0}, {2, 0}, {3, 1}, {4, 0}, {5, 1}, {6, 1}, {7, 1}, {8, 0},
        {9, 1}, {16, 1}, {255, 1}, {256, 2}, {1000, 2}, {0xFFFF, 2}, {0x10000, 4},
    };
    uint8_t val[0x10000];
    struct amoeba *am = NULL;
    void *buf = NULL;
    size_t hdr_len = 0;

    for (size_t i = 0; i < sizeof(val); i++)
        val[i] = (uint8_t)(i * 7 + 1);

    // size of the header alone
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_encode(am, &buf, &hdr_len), AMOEBA_OK);
    free(buf);
    amoeba_free(am);

    for (size_t c = 0; c < sizeof(cases) / sizeof(*cases); c++) {
        size_t size = cases[c].size;
        void *data = NULL;
        size_t sz = 0, len = 0;
        struct amoeba *decoded = NULL;

        am = NULL;
        buf = NULL;
        ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
        ASSERT_EQ(amoeba_add(&am, 7, size ? val : NULL, size), AMOEBA_OK);

        // value comes back with its original length and contents
        ASSERT_EQ(amoeba_get(am, 7, &data, &sz), AMOEBA_OK);
        ASSERT_EQ_SIZET(sz, size);
        if (size)
            ASSERT_EQ_MEM(data, val, size);

        // nothing but the tag, optional length prefix and value is stored
        ASSERT_EQ(amoeba_encode(am, &buf, &len), AMOEBA_OK);
        ASSERT_EQ_SIZET(len, hdr_len + sizeof(uint16_t) + cases[c].extra + size);

        // and it survives a round trip through the encoded form
        data = NULL;
        sz = 0;
        ASSERT_EQ(amoeba_decode(buf, len, &decoded), AMOEBA_OK);
        ASSERT_EQ(amoeba_get(decoded, 7, &data, &sz), AMOEBA_OK);
        ASSERT_EQ_SIZET(sz, size);
        if (size)
            ASSERT_EQ_MEM(data, val, size);

        free(buf);
        amoeba_free(decoded);
        amoeba_free(am);
    }
}

DEFINE_TEST(test_amoeba_add_duplicate_id)
    struct amoeba *am = NULL;
    struct amoeba_iter *iter = NULL;
    uint32_t val1 = 0xdeadbeef, val2 = 0xcafebabe;
    uint8_t other = 7;
    void *data = NULL;
    size_t sz = 0;
    int count = 0;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, &val1, sizeof(val1)), AMOEBA_OK);

    // same size, different size, and zero length: all rejected
    ASSERT_EQ(amoeba_add(&am, 42, &val2, sizeof(val2)), AMOEBA_ERR_EXISTS);
    ASSERT_EQ(amoeba_add(&am, 42, &other, sizeof(other)), AMOEBA_ERR_EXISTS);
    ASSERT_EQ(amoeba_add(&am, 42, NULL, 0), AMOEBA_ERR_EXISTS);

    // the original item is untouched and nothing was added
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_OK);
    ASSERT_EQ_SIZET(sz, sizeof(val1));
    ASSERT_EQ_MEM(data, &val1, sz);
    for (int rc = amoeba_iterate(am, &iter); rc == AMOEBA_OK; rc = amoeba_iterate(am, &iter))
        count++;
    ASSERT_EQ(count, 1);

    // after deleting, the ID can be added again
    ASSERT_EQ(amoeba_del(&am, 42), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, &val2, sizeof(val2)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_OK);
    ASSERT_EQ_MEM(data, &val2, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_null_val)
    struct amoeba *am = NULL;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, NULL, 4), AMOEBA_ERR_ARG);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_two_zero_bytes)
    struct amoeba *am = NULL;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, NULL, 0), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 43, NULL, 0), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_OK);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 43, &data, &sz), AMOEBA_OK);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, AMOEBA_OK);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_one_byte_del_one_byte)
    struct amoeba *am = NULL;
    uint8_t val = 71;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_OK);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    ASSERT_EQ(amoeba_del(&am, 42), AMOEBA_OK);
    data = NULL;
    sz = 0;
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_ERR_DNE);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, AMOEBA_OK);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_two_two_bytes_del_both)
    struct amoeba *am = NULL;
    struct amoeba_iter *iter = NULL;
    uint16_t id;
    uint16_t id1 = 42, val1 = 1234;
    uint16_t id2 = 43, val2 = 5678;
    void *data = NULL;
    size_t sz = 0;

    // create amoeba and add two 2-byte items
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, id1, &val1, sizeof(val1)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, id1, &data, &sz), AMOEBA_OK);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val1));
    ASSERT_EQ_MEM(data, &val1, sz);
    ASSERT_EQ(amoeba_add(&am, id2, &val2, sizeof(val2)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, id2, &data, &sz), AMOEBA_OK);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val2));
    ASSERT_EQ_MEM(data, &val2, sz);

    // create iterator and iterate both items
    ASSERT_EQ(amoeba_iterate(am, &iter), AMOEBA_OK);
    data = NULL;
    sz = 0;
    ASSERT_EQ(amoeba_iter_get(iter, &id, &data, &sz), AMOEBA_OK);
    ASSERT_EQ(id, id1);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val1));
    ASSERT_EQ_MEM(data, &val1, sz);
    ASSERT_EQ(amoeba_iterate(am, &iter), AMOEBA_OK);
    data = NULL;
    sz = 0;
    ASSERT_EQ(amoeba_iter_get(iter, &id, &data, &sz), AMOEBA_OK);
    ASSERT_EQ(id, id2);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val2));
    ASSERT_EQ_MEM(data, &val2, sz);
    ASSERT_EQ(amoeba_iterate(am, &iter), AMOEBA_STOP);
    ASSERT(iter == NULL);

    // delete both items
    ASSERT_EQ(amoeba_del(&am, id1), AMOEBA_OK);
    data = NULL;
    sz = 0;
    ASSERT_EQ(amoeba_get(am, id1, &data, &sz), AMOEBA_ERR_DNE);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, AMOEBA_OK);
    ASSERT_EQ(amoeba_del(&am, id2), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, id2, &data, &sz), AMOEBA_ERR_DNE);
    ASSERT(data == NULL);
    ASSERT_EQ_SIZET(sz, AMOEBA_OK);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_four_bytes)
    struct amoeba *am = NULL;
    struct amoeba_iter *iter = NULL;
    uint16_t id = 0;
    uint32_t val = 0xdeadbeef;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_OK);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    ASSERT_EQ(amoeba_iterate(am, &iter), AMOEBA_OK);
    data = NULL;
    sz = 0;
    ASSERT_EQ(amoeba_iter_get(iter, &id, &data, &sz), AMOEBA_OK);
    ASSERT_EQ(id, 42);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, &val, sz);
    ASSERT_EQ(amoeba_iterate(NULL, &iter), AMOEBA_STOP);
    ASSERT(iter == NULL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_add_eight_bytes)
    struct amoeba *am = NULL;
    uint64_t val = 0x1deadbeefdad;
    void *data = NULL;
    size_t sz = 0;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_OK);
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

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_OK);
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

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_OK);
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

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 42, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 42, &data, &sz), AMOEBA_OK);
    ASSERT(data != NULL);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ_MEM(data, val, sz);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_get_null_am)
    ASSERT_EQ(amoeba_get(NULL, 42, NULL, NULL), AMOEBA_ERR_ARG);
}

DEFINE_TEST(test_amoeba_get_invalid_id)
    struct amoeba *am = NULL;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, 0xFFFF, NULL, NULL), AMOEBA_ERR_ARG);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_del_null_am)
    ASSERT_EQ(amoeba_del(NULL, 42), AMOEBA_ERR_ARG);
}

DEFINE_TEST(test_amoeba_iterate_null_iter)
    struct amoeba *am = NULL;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_iterate(am, NULL), AMOEBA_ERR_ARG);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_iterate_null_am)
    struct amoeba_iter *iter = NULL;
    ASSERT_EQ(amoeba_iterate(NULL, &iter), AMOEBA_ERR_ARG);
}

DEFINE_TEST(test_amoeba_iterate_empty)
    struct amoeba *am = NULL;
    struct amoeba_iter *iter = NULL;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_iterate(am, &iter), AMOEBA_STOP);
    ASSERT(iter == NULL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_del_invalid_id)
    struct amoeba *am = NULL;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_del(&am, 0xFFFF), AMOEBA_ERR_ARG);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_del_nonexistent_item)
    struct amoeba *am = NULL;

    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_del(&am, 42), AMOEBA_ERR_DNE);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_decode_null_buf)
    struct amoeba *am = NULL;
    ASSERT_EQ(amoeba_decode(NULL, 0x1000, &am), AMOEBA_ERR_ARG);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_null_am)
    uint8_t buf[0x1000];
    ASSERT_EQ(amoeba_decode(buf, sizeof(buf), NULL), AMOEBA_ERR_ARG);
}

DEFINE_TEST(test_amoeba_decode_short_buf)
    uint8_t buf[11];
    struct amoeba *am = NULL;
    ASSERT_EQ(amoeba_decode(buf, sizeof(buf), &am), AMOEBA_ERR_TRUNC);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_invalid_sig)
    uint8_t buf[HEADER_SIZE];
    struct amoeba *am = NULL;
    memset(buf, 42, sizeof(buf));
    ASSERT_EQ(amoeba_decode(buf, sizeof(buf), &am), AMOEBA_ERR_SIG);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_invalid_size)
    uint8_t buf[HEADER_SIZE] = {
        'A', 'M',       // signature
        0, 0,           // minor version, flags
        0, 0, 0, 0,     // crc (invalid, but not checked yet)
        42, 0, 0, 0,    // inavlid size
    };
    struct amoeba *am = NULL;
    ASSERT_EQ(amoeba_decode(buf, sizeof(buf), &am), AMOEBA_ERR_SZ);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_invalid_crc)
    uint8_t buf[HEADER_SIZE] = {
        'A', 'M',   // signature
        0, 0,       // minor version, flags
        0, 0, 0, 0, // invalid crc
        0, 0, 0, 0, // size
    };
    struct amoeba *am = NULL;
    ASSERT_EQ(amoeba_decode(buf, sizeof(buf), &am), AMOEBA_ERR_CRC);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_empty)
    uint8_t buf[HEADER_SIZE] = {
        'A', 'M',               // signature
        0, 0,                   // minor version, flags
        0x18, 0x69, 0xcf, 0xcd, // crc
        0, 0, 0, 0,             // size
    };
    struct amoeba *am = NULL;
    ASSERT_EQ(amoeba_decode(buf, sizeof(buf), &am), AMOEBA_OK);
    ASSERT(am != NULL);
    amoeba_free(am);
}

// Build an encoding of raw item bytes with a correct CRC; returns its length
static size_t build_encoding(uint8_t *buf, const uint8_t *body, size_t size, uint8_t minor, uint8_t flags)
{
    struct amoeba_header hdr = { .signature = { 'A', 'M' }, .minor = minor, .flags = flags, .size = (uint32_t)size };
    header_pack(buf, &hdr);
    if (size)
        memcpy(buf + HEADER_SIZE, body, size);
    store32(buf + HEADER_CRC_OFFSET, crc32(0, buf, HEADER_SIZE + size), flags & HEADER_FLAG_BIG_ENDIAN);
    return HEADER_SIZE + size;
}

static int decode_body(const uint8_t *body, size_t size, uint8_t minor, uint8_t flags, struct amoeba **am)
{
    uint8_t buf[HEADER_SIZE + 64];
    size_t len = build_encoding(buf, body, size, minor, flags);
    return amoeba_decode(buf, len, am);
}

DEFINE_TEST(test_amoeba_decode_existing_am)
    uint8_t buf[HEADER_SIZE];
    struct amoeba *am = NULL, *existing;
    size_t len = build_encoding(buf, NULL, 0, 0, 0);
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    existing = am;
    // refused, rather than overwriting (and leaking) the existing amoeba
    ASSERT_EQ(amoeba_decode(buf, len, &am), AMOEBA_ERR_ARG);
    ASSERT(am == existing);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_decode_truncated_tag)
    const uint8_t body[] = { 0x01 };
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(body, sizeof(body), 0, 0, &am), AMOEBA_ERR_DATA);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_truncated_value)
    const uint8_t body[] = { 0x01, 0x80 };
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(body, sizeof(body), 0, 0, &am), AMOEBA_ERR_DATA);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_truncated_small_length)
    const uint8_t body[] = { 0x01, 0xa0 };
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(body, sizeof(body), 0, 0, &am), AMOEBA_ERR_DATA);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_truncated_medium_length)
    const uint8_t body[] = { 0x01, 0xc0, 0x01 };
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(body, sizeof(body), 0, 0, &am), AMOEBA_ERR_DATA);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_truncated_large_length)
    const uint8_t body[] = { 0x01, 0xe0, 0x01, 0x00, 0x00 };
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(body, sizeof(body), 0, 0, &am), AMOEBA_ERR_DATA);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_oversized_small_value)
    const uint8_t body[] = { 0x01, 0xa0, 0x02, 0x41 };
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(body, sizeof(body), 0, 0, &am), AMOEBA_ERR_DATA);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_oversized_large_value)
    const uint8_t body[] = { 0x01, 0xe0, 0xff, 0xff, 0xff, 0xff };
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(body, sizeof(body), 0, 0, &am), AMOEBA_ERR_DATA);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_duplicate_id)
    const uint8_t body[] = { 0x01, 0x00, 0x01, 0x00 };
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(body, sizeof(body), 0, 0, &am), AMOEBA_ERR_DATA);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_unsupported_version)
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(NULL, 0, 1, 0, &am), AMOEBA_ERR_VER);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_unknown_flags)
    struct amoeba *am = NULL;
    // any flag this version does not know is rejected, alone or with a known one
    ASSERT_EQ(decode_body(NULL, 0, 0, 0x02, &am), AMOEBA_ERR_VER);
    ASSERT_EQ(decode_body(NULL, 0, 0, 0x80, &am), AMOEBA_ERR_VER);
    ASSERT_EQ(decode_body(NULL, 0, 0, HEADER_FLAG_BIG_ENDIAN | 0x40, &am), AMOEBA_ERR_VER);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_decode_known_flags)
    struct amoeba *am = NULL;
    ASSERT_EQ(decode_body(NULL, 0, 0, 0, &am), AMOEBA_OK);
    amoeba_free(am);
    am = NULL;
    ASSERT_EQ(decode_body(NULL, 0, 0, HEADER_FLAG_BIG_ENDIAN, &am), AMOEBA_OK);
    amoeba_free(am);
}

// Malformed items must be rejected whichever byte order they are in
DEFINE_TEST(test_amoeba_decode_malformed_big_endian)
    struct amoeba *am = NULL;
    const uint8_t medium_length_cut[] = { 0xc0, 0x01, 0x01 };               // type 6, id 1
    const uint8_t large_length_cut[] = { 0xe0, 0x01, 0x00, 0x00, 0x00 };    // type 7, id 1
    const uint8_t large_oversized[] = { 0xe0, 0x01, 0xff, 0xff, 0xff, 0xff };
    const uint8_t small_oversized[] = { 0xa0, 0x01, 0x02, 0x41 };           // type 5, id 1
    const uint8_t duplicate_id[] = { 0x00, 0x01, 0x00, 0x01 };              // type 0, id 1 twice
    ASSERT_EQ(decode_body(medium_length_cut, sizeof(medium_length_cut), 0, HEADER_FLAG_BIG_ENDIAN, &am), AMOEBA_ERR_DATA);
    ASSERT_EQ(decode_body(large_length_cut, sizeof(large_length_cut), 0, HEADER_FLAG_BIG_ENDIAN, &am), AMOEBA_ERR_DATA);
    ASSERT_EQ(decode_body(large_oversized, sizeof(large_oversized), 0, HEADER_FLAG_BIG_ENDIAN, &am), AMOEBA_ERR_DATA);
    ASSERT_EQ(decode_body(small_oversized, sizeof(small_oversized), 0, HEADER_FLAG_BIG_ENDIAN, &am), AMOEBA_ERR_DATA);
    ASSERT_EQ(decode_body(duplicate_id, sizeof(duplicate_id), 0, HEADER_FLAG_BIG_ENDIAN, &am), AMOEBA_ERR_DATA);
    ASSERT(am == NULL);
}

DEFINE_TEST(test_amoeba_add_realloc_failure_keeps_amoeba)
    struct amoeba *am = NULL, *before;
    uint32_t val = 0x11223344;
    void *data;
    size_t sz;
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 1, &val, sizeof(val)), AMOEBA_OK);
    before = am;

    realloc_fails = 1;
    int rc = amoeba_add(&am, 2, &val, sizeof(val));
    realloc_fails = 0;

    ASSERT_EQ(rc, AMOEBA_ERR_MEM);
    ASSERT(am == before);
    ASSERT_EQ(amoeba_get(am, 1, &data, &sz), AMOEBA_OK);
    ASSERT_EQ_SIZET(sz, sizeof(val));
    ASSERT_EQ(amoeba_get(am, 2, &data, &sz), AMOEBA_ERR_DNE);
    amoeba_free(am);
}

#if SIZE_MAX > UINT32_MAX
DEFINE_TEST(test_amoeba_add_value_size_limit)
    struct amoeba *am = NULL, *before;
    uint8_t byte = 0;
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    before = am;

    // a length of 2^32 does not fit in the 4 bytes that record it
    ASSERT_EQ(amoeba_add(&am, 1, &byte, (size_t)UINT32_MAX + 1), AMOEBA_ERR_ARG);
    ASSERT(am == before);

    // with its 6 bytes of tag and length, 2^32 - 1 does not fit in the 32-bit
    // size of the encoded form either
    ASSERT_EQ(amoeba_add(&am, 1, &byte, UINT32_MAX), AMOEBA_ERR_SZ);
    ASSERT(am == before);

    // but 2^32 - 7 does, so it is only the allocation that fails (without
    // reading the value, which is just one byte here)
    realloc_fails = 1;
    int rc = amoeba_add(&am, 1, &byte, (size_t)UINT32_MAX - 6);
    realloc_fails = 0;
    ASSERT_EQ(rc, AMOEBA_ERR_MEM);
    ASSERT(am == before);
    amoeba_free(am);
}
#endif

DEFINE_TEST(test_amoeba_del_realloc_failure_still_deletes)
    struct amoeba *am = NULL;
    uint32_t val = 0x11223344;
    void *data;
    size_t sz;
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 1, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 2, &val, sizeof(val)), AMOEBA_OK);

    realloc_fails = 1;
    int rc = amoeba_del(&am, 1);
    realloc_fails = 0;

    ASSERT_EQ(rc, AMOEBA_OK);
    ASSERT(am != NULL);
    ASSERT_EQ(amoeba_get(am, 1, &data, &sz), AMOEBA_ERR_DNE);
    ASSERT_EQ(amoeba_get(am, 2, &data, &sz), AMOEBA_OK);
    ASSERT_EQ_MEM(data, &val, sizeof(val));
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_items_at_odd_offsets)
    // a 1-byte item puts every following tag and length at an odd offset
    struct amoeba *am = NULL, *dec = NULL;
    uint8_t one = 0x5a, med[300], lrg[70000];
    void *buf, *data;
    size_t len, sz;
    memset(med, 0x11, sizeof(med));
    memset(lrg, 0x22, sizeof(lrg));
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 1, &one, 1), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 2, med, sizeof(med)), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 3, &one, 1), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 4, lrg, sizeof(lrg)), AMOEBA_OK);
    ASSERT_EQ(amoeba_encode(am, &buf, &len), AMOEBA_OK);
    ASSERT_EQ(amoeba_decode(buf, len, &dec), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(dec, 2, &data, &sz), AMOEBA_OK);
    ASSERT_EQ_SIZET(sz, sizeof(med));
    ASSERT_EQ_MEM(data, med, sizeof(med));
    ASSERT_EQ(amoeba_get(dec, 4, &data, &sz), AMOEBA_OK);
    ASSERT_EQ_SIZET(sz, sizeof(lrg));
    ASSERT_EQ_MEM(data, lrg, sizeof(lrg));
    ASSERT_EQ(amoeba_del(&dec, 3), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(dec, 4, &data, &sz), AMOEBA_OK);
    free(buf);
    amoeba_free(dec);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_decode_does_not_modify_input)
    const uint8_t body[] = { 0x01, 0x20, 0x42 };    // id 1, 1-byte value
    uint8_t buf[HEADER_SIZE + sizeof(body)];
    uint8_t copy[sizeof(buf)];
    struct amoeba *am = NULL, *again = NULL;
    size_t len = build_encoding(buf, body, sizeof(body), 0, 0);
    memcpy(copy, buf, len);

    ASSERT_EQ(amoeba_decode(buf, len, &am), AMOEBA_OK);
    ASSERT_EQ_MEM(buf, copy, len);
    // the same buffer decodes again
    ASSERT_EQ(amoeba_decode(buf, len, &again), AMOEBA_OK);
    amoeba_free(again);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_decode_unaligned_buf)
    const uint8_t body[] = { 0x01, 0x20, 0x42 };
    uint8_t raw[1 + HEADER_SIZE + sizeof(body)];
    struct amoeba *am = NULL;
    // an odd address
    size_t len = build_encoding(raw + 1, body, sizeof(body), 0, 0);
    ASSERT_EQ(amoeba_decode(raw + 1, len, &am), AMOEBA_OK);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_iter_free_abandoned)
    struct amoeba *am = NULL;
    struct amoeba_iter *iter = NULL;
    uint8_t val = 1;
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 1, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 2, &val, sizeof(val)), AMOEBA_OK);

    // stop after the first item; sanitizers report the iterator if it leaks
    ASSERT_EQ(amoeba_iterate(am, &iter), AMOEBA_OK);
    ASSERT(iter != NULL);
    amoeba_iter_free(iter);
    amoeba_iter_free(NULL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_iterate_to_end_frees_iterator)
    struct amoeba *am = NULL;
    struct amoeba_iter *iter = NULL;
    uint8_t val = 1;
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 1, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_iterate(am, &iter), AMOEBA_OK);
    ASSERT_EQ(amoeba_iterate(am, &iter), AMOEBA_STOP);
    ASSERT(iter == NULL);
    amoeba_free(am);
}

DEFINE_TEST(test_header_byte_order_helpers)
    uint8_t b[4];
    store32(b, 0x01020304, 0);
    ASSERT_EQ(b[0], 4); ASSERT_EQ(b[1], 3); ASSERT_EQ(b[2], 2); ASSERT_EQ(b[3], 1);
    ASSERT_EQ_UINT32(load32(b, 0), 0x01020304);
    store32(b, 0x01020304, 1);
    ASSERT_EQ(b[0], 1); ASSERT_EQ(b[1], 2); ASSERT_EQ(b[2], 3); ASSERT_EQ(b[3], 4);
    ASSERT_EQ_UINT32(load32(b, 1), 0x01020304);
    store16(b, 0x0102, 0);
    ASSERT_EQ(b[0], 2); ASSERT_EQ(b[1], 1);
    ASSERT_EQ(load16(b, 0), 0x0102);
    store16(b, 0x0102, 1);
    ASSERT_EQ(b[0], 1); ASSERT_EQ(b[1], 2);
    ASSERT_EQ(load16(b, 1), 0x0102);
}

// Layout of the items and header, in the byte order the header's flags give
DEFINE_TEST(test_amoeba_encode_header_and_item_fields)
    struct amoeba *am = NULL;
    uint8_t *buf = NULL;
    size_t len = 0;
    uint8_t four[4] = { 1, 2, 3, 4 };
    static uint8_t med[256], lrg[65536];
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 0x123, four, sizeof(four)), AMOEBA_OK);   // type 3
    ASSERT_EQ(amoeba_add(&am, 2, med, sizeof(med)), AMOEBA_OK);         // type 6
    ASSERT_EQ(amoeba_add(&am, 3, lrg, sizeof(lrg)), AMOEBA_OK);         // type 7
    ASSERT_EQ(amoeba_encode(am, (void **)&buf, &len), AMOEBA_OK);

    // 12 byte header, then 2 + 4, 2 + 2 + 256, and 2 + 4 + 65536 bytes
    size_t items = 6 + 260 + 65542;
    ASSERT_EQ_SIZET(len, HEADER_SIZE + items);
    ASSERT_EQ(buf[0], 'A');
    ASSERT_EQ(buf[1], 'M');
    ASSERT_EQ(buf[HEADER_MINOR_OFFSET], 0);

    // the library writes the host's byte order and says so
    int big = host_is_big_endian();
    ASSERT_EQ(buf[HEADER_FLAGS_OFFSET], big ? HEADER_FLAG_BIG_ENDIAN : 0);
    ASSERT_EQ_UINT32(load32(buf + HEADER_SIZE_OFFSET, big), items);

    // CRC of the encoding with its own field zeroed
    uint32_t stored = load32(buf + HEADER_CRC_OFFSET, big);
    memset(buf + HEADER_CRC_OFFSET, 0, 4);
    ASSERT_EQ_UINT32(crc32(0, buf, len), stored);

    // tags (type << 13 | id) and lengths in that order
    uint8_t expect[6];
    store16(expect, (3 << 13) | 0x123, big);
    ASSERT_EQ_MEM(buf + 12, expect, 2);
    ASSERT_EQ_MEM(buf + 14, four, 4);
    store16(expect, (6 << 13) | 2, big);
    store16(expect + 2, 256, big);
    ASSERT_EQ_MEM(buf + 18, expect, 4);
    size_t lrg_off = 18 + 4 + 256;
    store16(expect, (7 << 13) | 3, big);
    store32(expect + 2, 65536, big);
    ASSERT_EQ_MEM(buf + lrg_off, expect, 6);

    free(buf);
    amoeba_free(am);
}

// Append an item header in the given byte order; returns its size
static size_t put_item(uint8_t *p, int big, uint8_t type, uint16_t id, uint32_t len)
{
    store16(p, (uint16_t)((type << 13) | id), big);
    if (type == 6) {
        store16(p + 2, (uint16_t)len, big);
        return 4;
    }
    if (type == 7) {
        store32(p + 2, len, big);
        return 6;
    }
    if (type == 5) {
        p[2] = (uint8_t)len;
        return 3;
    }
    return 2;
}

// Store an integer of n bytes in the given byte order
static void put_int(uint8_t *p, int big, uint64_t v, size_t n)
{
    for (size_t i = 0; i < n; i++)
        p[big ? n - 1 - i : i] = (uint8_t)(v >> (8 * i));
}

// Both byte orders decode to the same amoeba, whichever the host is
DEFINE_TEST(test_amoeba_decode_either_byte_order)
    static uint8_t body[2][80000], pattern[70000];
    size_t sizes[2];
    uint8_t *encoded[2];
    size_t lens[2];
    for (size_t i = 0; i < sizeof(pattern); i++)
        pattern[i] = (uint8_t)(i * 7 + 1);

    for (int big = 0; big <= 1; big++) {
        uint8_t *p = body[big];
        p += put_item(p, big, 2, 3, 0); put_int(p, big, 0x0102, 2); p += 2;                 // 2 byte integer
        p += put_item(p, big, 3, 1, 0); put_int(p, big, 0x01020304, 4); p += 4;             // 4 byte integer
        p += put_item(p, big, 4, 5, 0); put_int(p, big, 0x0102030405060708ull, 8); p += 8;  // 8 byte integer
        p += put_item(p, big, 1, 4, 0); *p++ = 0xab;                                        // 1 byte: nothing to swap
        p += put_item(p, big, 5, 9, 3);                 // 3 bytes: arbitrary, never swapped
        memcpy(p, pattern, 3); p += 3;
        p += put_item(p, big, 6, 0x123, 300);           // medium
        memcpy(p, pattern, 300); p += 300;
        p += put_item(p, big, 7, 7, 70000);             // large
        memcpy(p, pattern, 70000); p += 70000;
        p += put_item(p, big, 0, 8191, 0);              // no data
        sizes[big] = (size_t)(p - body[big]);

        uint8_t *buf = malloc(HEADER_SIZE + sizes[big]);
        ASSERT(buf != NULL);
        size_t len = build_encoding(buf, body[big], sizes[big], 0, big ? HEADER_FLAG_BIG_ENDIAN : 0);
        struct amoeba *am = NULL;
        ASSERT_EQ(amoeba_decode(buf, len, &am), AMOEBA_OK);
        free(buf);

        // the integers read back as integers, in the host's byte order
        void *data = NULL;
        size_t sz = 0;
        uint16_t v16;
        uint32_t v32;
        uint64_t v64;
        ASSERT_EQ(amoeba_get(am, 3, &data, &sz), AMOEBA_OK);
        ASSERT_EQ_SIZET(sz, 2);
        memcpy(&v16, data, sizeof(v16));
        ASSERT_EQ(v16, 0x0102);
        ASSERT_EQ(amoeba_get(am, 1, &data, &sz), AMOEBA_OK);
        ASSERT_EQ_SIZET(sz, 4);
        memcpy(&v32, data, sizeof(v32));
        ASSERT_EQ_UINT32(v32, 0x01020304);
        ASSERT_EQ(amoeba_get(am, 5, &data, &sz), AMOEBA_OK);
        ASSERT_EQ_SIZET(sz, 8);
        memcpy(&v64, data, sizeof(v64));
        ASSERT(v64 == 0x0102030405060708ull);
        ASSERT_EQ(amoeba_get(am, 4, &data, &sz), AMOEBA_OK);
        ASSERT_EQ(*(uint8_t *)data, 0xab);

        // the others are left as they were
        static const struct { uint16_t id; size_t size; } opaque[] = {
            { 9, 3 }, { 0x123, 300 }, { 7, 70000 }, { 8191, 0 },
        };
        for (size_t i = 0; i < 4; i++) {
            data = NULL;
            ASSERT_EQ(amoeba_get(am, opaque[i].id, &data, &sz), AMOEBA_OK);
            ASSERT_EQ_SIZET(sz, opaque[i].size);
            if (sz)
                ASSERT_EQ_MEM(data, pattern, sz);
        }

        // and the iteration order is the order they were written in
        static const uint16_t order[] = { 3, 1, 5, 4, 9, 0x123, 7, 8191 };
        struct amoeba_iter *iter = NULL;
        size_t n = 0;
        int rc = amoeba_iterate(am, &iter);
        while (rc == AMOEBA_OK) {
            uint16_t id;
            ASSERT_EQ(amoeba_iter_get(iter, &id, &data, &sz), AMOEBA_OK);
            ASSERT(n < 8);
            ASSERT_EQ(id, order[n]);
            n++;
            rc = amoeba_iterate(am, &iter);
        }
        ASSERT_EQ(rc, AMOEBA_STOP);
        ASSERT_EQ_SIZET(n, 8);

        // it encodes in the host's order, whichever order it came in
        ASSERT_EQ(amoeba_encode(am, (void **)&encoded[big], &lens[big]), AMOEBA_OK);
        amoeba_free(am);
    }

    ASSERT_EQ_SIZET(lens[0], lens[1]);
    ASSERT_EQ_MEM(encoded[0], encoded[1], lens[0]);
    ASSERT_EQ(encoded[0][HEADER_FLAGS_OFFSET], host_is_big_endian() ? HEADER_FLAG_BIG_ENDIAN : 0);
    free(encoded[0]);
    free(encoded[1]);
}

// An integer added in memory survives an encode and decode on the same host
DEFINE_TEST(test_amoeba_integers_round_trip)
    struct amoeba *am = NULL, *decoded = NULL;
    uint16_t a = 0x1234;
    uint32_t b = 0x12345678;
    uint64_t c = 0x123456789abcdef0ull;
    uint8_t *buf;
    size_t len, sz;
    void *data;
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 1, &a, sizeof(a)), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 2, &b, sizeof(b)), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, 3, &c, sizeof(c)), AMOEBA_OK);
    ASSERT_EQ(amoeba_encode(am, (void **)&buf, &len), AMOEBA_OK);
    ASSERT_EQ(amoeba_decode(buf, len, &decoded), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(decoded, 1, &data, &sz), AMOEBA_OK);
    ASSERT_EQ_MEM(data, &a, sizeof(a));
    ASSERT_EQ(amoeba_get(decoded, 2, &data, &sz), AMOEBA_OK);
    ASSERT_EQ_MEM(data, &b, sizeof(b));
    ASSERT_EQ(amoeba_get(decoded, 3, &data, &sz), AMOEBA_OK);
    ASSERT_EQ_MEM(data, &c, sizeof(c));
    free(buf);
    amoeba_free(decoded);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_encode_null_am)
    void *buf = NULL;
    size_t len = 0;
    ASSERT_EQ(amoeba_encode(NULL, &buf, &len), AMOEBA_ERR_ARG);
    ASSERT(buf == NULL);
    ASSERT_EQ(len, AMOEBA_OK);
}

DEFINE_TEST(test_amoeba_encode_null_buf)
    struct amoeba *am = NULL;
    size_t len = 0;
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_encode(am, NULL, &len), AMOEBA_ERR_ARG);
    ASSERT_EQ(len, AMOEBA_OK);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_encode_null_len)
    struct amoeba *am = NULL;
    void *buf = NULL;
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_encode(am, &buf, NULL), AMOEBA_ERR_ARG);
    ASSERT(buf == NULL);
    amoeba_free(am);
}

DEFINE_TEST(test_amoeba_encode_empty)
    struct amoeba *am = NULL;
    void *buf = NULL;
    size_t len = 0;
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_encode(am, &buf, &len), AMOEBA_OK);
    ASSERT(buf != NULL);
    ASSERT_EQ(len, 12);
    amoeba_free(am);
    free(buf);
}

DEFINE_TEST(test_amoeba_encode_decode)
    struct amoeba *am = NULL;
    void *buf = NULL;
    size_t len = 0;
    uint16_t id = 42, val = 12345;
    void *data = NULL;
    size_t data_len = 0;

    // create amoeba w/ 1 item
    ASSERT_EQ(amoeba_alloc(&am), AMOEBA_OK);
    ASSERT_EQ(amoeba_add(&am, id, &val, sizeof(val)), AMOEBA_OK);
    ASSERT_EQ(amoeba_get(am, id, &data, &data_len), AMOEBA_OK);
    ASSERT_EQ_SIZET(data_len, sizeof(val));
    ASSERT_EQ_MEM(data, &val, data_len);

    // encode
    ASSERT_EQ(amoeba_encode(am, &buf, &len), AMOEBA_OK);
    amoeba_free(am);
    am = NULL;

    // decode
    ASSERT_EQ(amoeba_decode(buf, len, &am), AMOEBA_OK);
    free(buf);

    // verify decoded amoeba has the item
    data = NULL;
    data_len = 0;
    ASSERT_EQ(amoeba_get(am, id, &data, &data_len), AMOEBA_OK);
    ASSERT_EQ_SIZET(data_len, sizeof(val));
    ASSERT_EQ_MEM(data, &val, data_len);
    amoeba_free(am);
}

DEFINE_TEST(test_crc32_with_zero_init_crc)
    uint8_t buf[] = { 0x1, 0x2, 0x3, 0x4 };
    ASSERT_EQ_UINT32(crc32(AMOEBA_OK, (void *)buf, sizeof(buf)), 0xb63cfbcd);
}

int main(void)
{
    return 0;
}
