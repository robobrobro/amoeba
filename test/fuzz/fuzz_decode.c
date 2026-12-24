/*
 * libFuzzer harness for decoding untrusted data.
 *
 * The first input byte selects how the rest is used:
 *  - bit 0 clear: the rest is the item bytes. They get a valid header and CRC,
 *    so the fuzzer reaches the item checks instead of stopping at the CRC.
 *  - bit 0 set: the rest is the whole encoding, so header handling is covered.
 *
 * Whatever decodes is then read back (get, iterate), re-encoded, which must
 * reproduce the input's items, and modified (add, delete). Memory errors and
 * undefined behavior are caught by building with AddressSanitizer and UBSan.
 */
#include "amoeba.h"
#include "crc32.h"
#include "header.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(_expr) do { if (!(_expr)) abort(); } while (0)

static void exercise(const uint8_t *buf, size_t len)
{
    struct amoeba *am = NULL;

    if (amoeba_decode(buf, len, &am) != AMOEBA_OK) {
        CHECK(am == NULL);
        return;
    }

    // every item can be reached by iterating and by looking it up
    struct amoeba_iter *it = NULL;
    uint16_t first = 0;
    size_t count = 0;
    int rc = amoeba_iterate(am, &it);
    while (rc == AMOEBA_OK) {
        uint16_t id;
        void *val = NULL;
        size_t size = 0, size2 = 0;
        volatile uint8_t sink = 0;

        CHECK(amoeba_iter_get(it, &id, &val, &size) == AMOEBA_OK);
        for (size_t i = 0; i < size; i++)
            sink ^= ((uint8_t *)val)[i];

        void *val2 = NULL;
        CHECK(amoeba_get(am, id, &val2, &size2) == AMOEBA_OK);
        CHECK(size2 == size && (size == 0 || val2 == val));

        if (!count++)
            first = id;
        rc = amoeba_iterate(am, &it);
    }
    CHECK(rc == AMOEBA_STOP);
    CHECK(it == NULL);

    // an iterator can be abandoned part way
    rc = amoeba_iterate(am, &it);
    CHECK((rc == AMOEBA_OK) == (count != 0));
    amoeba_iter_free(it);

    // what decoded encodes to the same items. The header can differ: decode
    // accepts any patch version, and encode writes the current one.
    uint8_t *out = NULL;
    size_t out_len = 0;
    CHECK(amoeba_encode(am, (void **)&out, &out_len) == AMOEBA_OK);
    CHECK(out_len == len);
    CHECK(memcmp(out + offsetof(struct amoeba_header, size), buf + offsetof(struct amoeba_header, size),
                  len - offsetof(struct amoeba_header, size)) == 0);

    // and that decodes again to the same encoding
    struct amoeba *again = NULL;
    CHECK(amoeba_decode(out, out_len, &again) == AMOEBA_OK);
    void *out2 = NULL;
    size_t out2_len = 0;
    CHECK(amoeba_encode(again, &out2, &out2_len) == AMOEBA_OK);
    CHECK(out2_len == out_len && memcmp(out2, out, out_len) == 0);
    free(out2);
    amoeba_free(again);
    free(out);

    // it can be changed afterwards
    if (count)
        CHECK(amoeba_del(&am, first) == AMOEBA_OK);
    rc = amoeba_add(&am, first, "x", 1);
    CHECK(rc == AMOEBA_OK || rc == AMOEBA_ERR_EXISTS);

    amoeba_free(am);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size == 0)
        return 0;

    int raw = data[0] & 1;
    data++;
    size--;

    if (raw) {
        // a copy of exactly the right size, so reads past the end are caught
        uint8_t *buf = malloc(size ? size : 1);
        CHECK(buf);
        memcpy(buf, data, size);
        exercise(buf, size);
        free(buf);
        return 0;
    }

    size_t len = sizeof(struct amoeba_header) + size;
    uint8_t *buf = malloc(len);
    CHECK(buf);

    struct amoeba_header hdr = { .size = (uint32_t)size };
    memcpy(hdr.signature.bytes, "AM", sizeof(hdr.signature.bytes));
    memcpy(buf, &hdr, sizeof(hdr));
    if (size)
        memcpy(buf + sizeof(hdr), data, size);
    hdr.crc = crc32(0, buf, len);
    memcpy(buf + offsetof(struct amoeba_header, crc), &hdr.crc, sizeof(hdr.crc));

    exercise(buf, len);
    free(buf);
    return 0;
}
