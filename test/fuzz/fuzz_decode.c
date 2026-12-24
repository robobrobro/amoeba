/*
 * libFuzzer harness for decoding untrusted data.
 *
 * The first input byte selects how the rest is used:
 *  - bit 0 clear: the rest is the item bytes. They get a valid header and CRC,
 *    so the fuzzer reaches the item checks instead of stopping at the CRC. Bit 1
 *    picks the byte order the header declares for them, so both are covered.
 *  - bit 0 set: the rest is the whole encoding, so header handling is covered.
 *
 * Whatever decodes is then read back (get, iterate), re-encoded, and modified
 * (add, delete). The re-encoding is in the host's byte order, so it must equal
 * the input if that was too, and otherwise decode to the same encoding again.
 * Memory errors and undefined behavior are caught by building with
 * AddressSanitizer and UBSan.
 */
#include "amoeba.h"
#include "crc32.h"
#include "header.h"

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

    // what decoded encodes in the host's byte order. Only an input already in
    // that order has to come back byte for byte, as the version and the known
    // flags are all the header holds besides its CRC and size.
    uint8_t *out = NULL;
    size_t out_len = 0;
    CHECK(amoeba_encode(am, (void **)&out, &out_len) == AMOEBA_OK);
    CHECK(out_len == len);
    CHECK(out[HEADER_FLAGS_OFFSET] == (host_is_big_endian() ? HEADER_FLAG_BIG_ENDIAN : 0));
    if (buf[HEADER_FLAGS_OFFSET] == out[HEADER_FLAGS_OFFSET])
        CHECK(memcmp(out, buf, len) == 0);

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

    int flags = data[0];
    int raw = flags & 1;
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

    size_t len = HEADER_SIZE + size;
    uint8_t *buf = malloc(len);
    CHECK(buf);

    int big = (flags & 2) != 0;
    struct amoeba_header hdr = {
        .signature = { 'A', 'M' },
        .flags = big ? HEADER_FLAG_BIG_ENDIAN : 0,
        .size = (uint32_t)size,
    };
    header_pack(buf, &hdr);
    if (size)
        memcpy(buf + HEADER_SIZE, data, size);
    store32(buf + HEADER_CRC_OFFSET, crc32(0, buf, len), big);

    exercise(buf, len);
    free(buf);
    return 0;
}
