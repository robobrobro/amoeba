#include "amoeba.h"
#include "crc32.h"
#include "header.h"

#include <stdlib.h>
#include <string.h>

#ifndef NDEBUG
#include <stdio.h>
#define ERROR(_f, ...) fprintf(stderr, "%s:%d:" _f, __FILE__, __LINE__, ##__VA_ARGS__)
#else
#define ERROR(_f, ...)
#endif

#define SIGNATURE       "AM"
#define MINOR_VERSION   0

#define TYPE_0BYTE      0
#define TYPE_1BYTE      1
#define TYPE_2BYTE      2
#define TYPE_4BYTE      3
#define TYPE_8BYTE      4
#define TYPE_SML        5
#define TYPE_MED        6
#define TYPE_LRG        7

#define TAG_ID_BITS     13
#define TAG_ID_MASK     ((1u << TAG_ID_BITS) - 1)
#define MAX_ID          TAG_ID_MASK     ///< Largest ID that fits in a tag

#define MAX_SIZE_SML    0x100
#define MAX_SIZE_MED    0x10000
#define MAX_SIZE_LRG    0x100000000

struct amoeba
{
    size_t size;
    uint8_t data[0];
};

struct amoeba_iter
{
    struct amoeba *am;
    size_t off;
};

static inline void * array_end(void *arr, size_t len) { return (void *)((uintptr_t)arr + len); }

typedef uint16_t tag;

// Items sit at any byte offset, so access them with memcpy rather than through
// a pointer that may be misaligned. In memory they are in host byte order.
static inline void tag_set(void *dst, uint8_t type, uint16_t id)
{
    tag t = (tag)(((type & 0x7) << TAG_ID_BITS) | (id & TAG_ID_MASK));
    memcpy(dst, &t, sizeof(t));
}
static inline tag tag_load(const void *src) { tag t; memcpy(&t, src, sizeof(t)); return t; }
static inline uint8_t tag_get_type(tag t) { return (uint8_t)(t >> TAG_ID_BITS); }
static inline uint16_t tag_get_id(tag t) { return (uint16_t)(t & TAG_ID_MASK); }
static int get_tlv(struct amoeba *am, uint16_t id, void **t_out, void **val, size_t *size, size_t *size_size);
static int get_tlv_size(struct amoeba *am, void *t, size_t *size, size_t *size_size);
static int validate_items(struct amoeba *am, int foreign);

int amoeba_alloc(struct amoeba **am)
{
    if (!am || *am)
        return AMOEBA_ERR_ARG;

    if (!(*am = malloc(sizeof(**am))))
        return AMOEBA_ERR_MEM;

    (*am)->size = 0;

    return 0;
}

void amoeba_free(struct amoeba *am)
{
    if (am)
        free(am);
}

int amoeba_add(struct amoeba **am, uint16_t id, void *val, size_t size)
{
    int rc;
    uint8_t type;
    void *t;
    size_t alloc_size = sizeof(tag);
    uint8_t *val_ptr;

    if (!am)
        return AMOEBA_ERR_ARG;

    rc = amoeba_get(*am, id, NULL, NULL);
    if (rc == AMOEBA_OK)
        return AMOEBA_ERR_EXISTS;
    if (rc != AMOEBA_ERR_DNE)
        return rc;

    // the largest length a large value can record is MAX_SIZE_LRG - 1, and the
    // item size computed below must not wrap
    if ((size == 0 && val) || (size > 0 && !val) || size >= MAX_SIZE_LRG ||
        size > SIZE_MAX - sizeof(tag) - sizeof(uint32_t))
        return AMOEBA_ERR_ARG;

    if (size == 0) {
        type = TYPE_0BYTE;
    }
    else if (size == 1) {
        type = TYPE_1BYTE;
        alloc_size += 1;
    }
    else if (size == 2) {
        type = TYPE_2BYTE;
        alloc_size += 2;
    }
    // The 4 and 8 byte types carry no length, so use them only for values that
    // fill them exactly. Other sizes (3, 5, 6, 7, ...) get a length prefix
    // rather than padding, so no uninitialized bytes are stored or encoded and
    // the original length is preserved.
    else if (size == 4) {
        type = TYPE_4BYTE;
        alloc_size += 4;
    }
    else if (size == 8) {
        type = TYPE_8BYTE;
        alloc_size += 8;
    }
    else if (size < MAX_SIZE_SML) {
        type = TYPE_SML;
        alloc_size += 1 + size;
    }
    else if (size < MAX_SIZE_MED) {
        type = TYPE_MED;
        alloc_size += 2 + size;
    }
    else {
        type = TYPE_LRG;
        alloc_size += 4 + size;
    }

    // the header records the size of the items in 32 bits
    if (alloc_size > UINT32_MAX - (*am)->size)
        return AMOEBA_ERR_SZ;

    alloc_size += (*am)->size;

    // keep the original on failure, so the caller does not lose its data
    struct amoeba *grown = realloc(*am, sizeof(**am) + alloc_size);
    if (!grown)
        return AMOEBA_ERR_MEM;
    *am = grown;

    t = (typeof(t)) ((uintptr_t) &(*am)->data + (*am)->size);
    tag_set(t, type, id);
    (*am)->size = alloc_size;

    val_ptr = (typeof(val_ptr)) ((uintptr_t) t + sizeof(tag));

    if (type == TYPE_SML) {
        *val_ptr = (uint8_t) size;
        val_ptr += 1;
    }
    else if (type == TYPE_MED) {
        uint16_t val_size = (uint16_t) size;
        memcpy(val_ptr, &val_size, sizeof(val_size));
        val_ptr += sizeof(val_size);
    }
    else if (type == TYPE_LRG) {
        uint32_t val_size = (uint32_t) size;
        memcpy(val_ptr, &val_size, sizeof(val_size));
        val_ptr += sizeof(val_size);
    }

    if (size)
        memcpy((void *) val_ptr, val, size);

    return 0;
}

int amoeba_get(struct amoeba *am, uint16_t id, void **val, size_t *size)
{
    return get_tlv(am, id, NULL, val, size, NULL);
}

int amoeba_del(struct amoeba **am, uint16_t id)
{
    int rc;
    void *t;
    void *data;
    size_t len, len_sz;

    if (!am)
        return AMOEBA_ERR_ARG;

    if ((rc = get_tlv(*am, id, &t, &data, &len, &len_sz)) != 0)
        return rc;

    void *am_end = array_end((void *)&(*am)->data[0], (*am)->size);
    void *tlv_end = array_end(t, sizeof(tag) + len_sz + len);
    if (tlv_end < am_end)
        memmove(t, tlv_end, (size_t)((uintptr_t)am_end - (uintptr_t)tlv_end));

    (*am)->size -= sizeof(tag) + len_sz + len;

    // Shrinking is only an optimization. If it fails the item is still gone
    // and the original allocation stays valid, so this is not an error.
    struct amoeba *shrunk = realloc(*am, sizeof(**am) + (*am)->size);
    if (shrunk)
        *am = shrunk;

    return 0;
}

int amoeba_encode(struct amoeba *am, void **buf, size_t *len)
{
    if (!am || !buf || !len)
        return AMOEBA_ERR_ARG;

    if (am->size > UINT32_MAX)
        return AMOEBA_ERR_TRUNC;

    *len = HEADER_SIZE + am->size;
    uint8_t *out = malloc(*len);
    if (!out)
        return AMOEBA_ERR_MEM;

    struct amoeba_header hdr = {
        .signature = { SIGNATURE[0], SIGNATURE[1] },
        .minor = MINOR_VERSION,
        .flags = host_is_big_endian() ? HEADER_FLAG_BIG_ENDIAN : 0,
        .crc = 0,
        .size = (uint32_t) am->size,
    };

    header_pack(out, &hdr);
    memcpy(out + HEADER_SIZE, am->data, am->size);

    // the CRC is calculated with its own field as zero
    store32(out + HEADER_CRC_OFFSET, crc32(0, out, *len), host_is_big_endian());
    *buf = out;

    return AMOEBA_OK;
}

int amoeba_decode(const void *buf, size_t len, struct amoeba **am)
{
    // like amoeba_alloc, refuse to overwrite (and so leak) an existing amoeba
    if (!buf || !am || *am)
        return AMOEBA_ERR_ARG;

    if (len < HEADER_SIZE)
        return AMOEBA_ERR_TRUNC;

    // decode the header from bytes: buf may be unaligned, must not be written to,
    // and may be in either byte order
    const uint8_t *bytes = buf;
    struct amoeba_header hdr;
    header_unpack(&hdr, bytes);

    if (memcmp(hdr.signature, SIGNATURE, sizeof(hdr.signature)) != 0)
        return AMOEBA_ERR_SIG;

    if (len != HEADER_SIZE + (size_t)hdr.size)
        return AMOEBA_ERR_SZ;

    // Before 1.0 the minor version marks incompatible layouts. A flag this
    // version does not know could change how the items are read, so reject it.
    if (hdr.minor != MINOR_VERSION || (hdr.flags & ~HEADER_FLAGS_KNOWN))
        return AMOEBA_ERR_VER;

    // The CRC covers the whole buffer with its own field read as zero. Objects
    // with static storage duration are zero-initialized, so no initializer.
    static const uint8_t zero_crc[sizeof(hdr.crc)];
    uint32_t calc_crc = crc32(0, bytes, HEADER_CRC_OFFSET);
    calc_crc = crc32(calc_crc, zero_crc, sizeof(zero_crc));
    calc_crc = crc32(calc_crc, bytes + HEADER_SIZE_OFFSET, len - HEADER_SIZE_OFFSET);

    if (hdr.crc != calc_crc)
        return AMOEBA_ERR_CRC;

    struct amoeba *out = malloc(sizeof(*out) + hdr.size);
    if (!out)
        return AMOEBA_ERR_MEM;

    memcpy(out->data, bytes + HEADER_SIZE, hdr.size);
    out->size = hdr.size;

    // the CRC only catches accidents, so the items still need checking, and
    // items in the other byte order are converted to the host's as they are
    int foreign = ((hdr.flags & HEADER_FLAG_BIG_ENDIAN) != 0) != host_is_big_endian();
    int rc = validate_items(out, foreign);
    if (rc != AMOEBA_OK) {
        free(out);
        return rc;
    }

    *am = out;
    return AMOEBA_OK;
}

// Reverse the n bytes at p
static void swap_in_place(uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n / 2; i++) {
        uint8_t tmp = p[i];
        p[i] = p[n - 1 - i];
        p[n - 1 - i] = tmp;
    }
}

// Check that every item lies wholly within the data and that no ID repeats, and if
// @p foreign, convert the tags and lengths from the other byte order to the host's.
// The other functions rely on this and do not check the values' bounds themselves.
static int validate_items(struct amoeba *am, int foreign)
{
    uint8_t seen[(MAX_ID + 1) / 8] = {0};
    size_t off = 0;

    while (off < am->size) {
        size_t val_sz = 0, val_sz_sz = 0;
        tag t;

        if (am->size - off < sizeof(t))
            return AMOEBA_ERR_DATA;

        if (foreign)
            swap_in_place(&am->data[off], sizeof(t));
        t = tag_load(&am->data[off]);

        // convert the length, if it fits, before get_tlv_size reads it
        if (foreign) {
            size_t room = am->size - off - sizeof(t);
            uint8_t type = tag_get_type(t);
            if (type == TYPE_MED && room >= sizeof(uint16_t))
                swap_in_place(&am->data[off + sizeof(t)], sizeof(uint16_t));
            else if (type == TYPE_LRG && room >= sizeof(uint32_t))
                swap_in_place(&am->data[off + sizeof(t)], sizeof(uint32_t));
        }

        int rc = get_tlv_size(am, &am->data[off], &val_sz, &val_sz_sz);
        if (rc != 0)
            return rc;

        // get_tlv_size checked that the length field fits
        off += sizeof(t) + val_sz_sz;
        if (val_sz > am->size - off)
            return AMOEBA_ERR_DATA;

        // the 2, 4 and 8 byte types hold integers (or floats), so those change
        // byte order too. Longer values are arbitrary bytes and are left as they are.
        uint8_t type = tag_get_type(t);
        if (foreign && (type == TYPE_2BYTE || type == TYPE_4BYTE || type == TYPE_8BYTE))
            swap_in_place(&am->data[off], val_sz);
        off += val_sz;

        uint16_t id = tag_get_id(t);
        uint8_t bit = (uint8_t)(1u << (id % 8));
        if (seen[id / 8] & bit)
            return AMOEBA_ERR_DATA;
        seen[id / 8] |= bit;
    }

    return AMOEBA_OK;
}

int amoeba_iterate(struct amoeba *am, struct amoeba_iter **iter)
{
    if (!iter)
        return AMOEBA_ERR_ARG;

    if (!(*iter)) {
        if (!am)
            return AMOEBA_ERR_ARG;

        if (am->size == 0)
            return AMOEBA_STOP;

        *iter = malloc(sizeof(**iter));
        if (!(*iter))
            return AMOEBA_ERR_MEM;

        (*iter)->am = am;
        (*iter)->off = 0;
        return AMOEBA_OK;
    }

    void *t = (void *) ((uintptr_t) &((*iter)->am)->data[(*iter)->off]);
    (*iter)->off += sizeof(tag);
    size_t val_sz = 0, val_sz_sz = 0;
    int rc = get_tlv_size((*iter)->am, t, &val_sz, &val_sz_sz);

    if (rc != 0)
        return rc;

    (*iter)->off += val_sz_sz + val_sz;

    if ((*iter)->off >= (*iter)->am->size) {
        free(*iter);
        *iter = NULL;
        return AMOEBA_STOP;
    }

    return AMOEBA_OK;
}

void amoeba_iter_free(struct amoeba_iter *iter)
{
    free(iter);
}

int amoeba_iter_get(struct amoeba_iter *iter, uint16_t *id, void **val, size_t *size)
{
    if (!iter)
        return AMOEBA_ERR_ARG;

    void *t = (void *) ((uintptr_t) &iter->am->data[iter->off]);

    if (id)
        *id = tag_get_id(tag_load(t));

    size_t val_sz = 0, val_sz_sz = 0;
    int rc = get_tlv_size(iter->am, t, &val_sz, &val_sz_sz);

    if (rc != 0)
        return rc;

    if (val && val_sz > 0)
        *val = &iter->am->data[iter->off + sizeof(tag) + val_sz_sz];

    if (size)
        *size = val_sz;

    return AMOEBA_OK;
}

static int get_tlv(struct amoeba *am, uint16_t id, void **t_out, void **val, size_t *size, size_t *size_size)
{
    int rc;
    void *t;
    size_t off, val_sz, val_sz_sz;
    uint16_t tid;

    if (!am || id > MAX_ID)
        return AMOEBA_ERR_ARG;

    off = 0;
    while (off < am->size) {
        t = &am->data[off];
        off += sizeof(tag);
        tid = tag_get_id(tag_load(t));
        val_sz = 0;
        val_sz_sz = 0;
        rc = get_tlv_size(am, t, &val_sz, &val_sz_sz);

        if (rc != 0)
            return rc;

        off += val_sz_sz;

        if (tid == id) {
            if (t_out)
                *t_out = t;
            if (val && val_sz > 0)
                *val = &am->data[off];
            if (size)
                *size = val_sz;
            if (size_size)
                *size_size = val_sz_sz;
            return 0;
        }

        off += val_sz;
    }

    return AMOEBA_ERR_DNE;
}

static int get_tlv_size(struct amoeba *am, void *t, size_t *size, size_t *size_size)
{
    size_t val_sz, val_sz_sz, off;
    uint8_t type;

    if (!am || !t || (!size && !size_size))
        return AMOEBA_ERR_ARG;

    off = (size_t)((uintptr_t)t + sizeof(tag) - (uintptr_t)&am->data[0]);
    type = tag_get_type(tag_load(t));

    switch (type) {
        case TYPE_0BYTE:
            val_sz_sz = 0;
            val_sz = 0;
            break;
        case TYPE_1BYTE:
            val_sz_sz = 0;
            val_sz = 1;
            break;
        case TYPE_2BYTE:
            val_sz_sz = 0;
            val_sz = 2;
            break;
        case TYPE_4BYTE:
            val_sz_sz = 0;
            val_sz = 4;
            break;
        case TYPE_8BYTE:
            val_sz_sz = 0;
            val_sz = 8;
            break;
        case TYPE_SML:
            if (off >= am->size) {
                ERROR("off (%zu/0x%zx) > am->size (%zu/0x%zx)\n", off, off, am->size, am->size);
                return AMOEBA_ERR_DATA;
            }
            val_sz_sz = sizeof(uint8_t);
            val_sz = am->data[off];
            break;
        case TYPE_MED:
            val_sz_sz = sizeof(uint16_t);
            if ((am->size - off) < val_sz_sz) {
                ERROR("am->size (%zu/0x%zx) - off (%zu/0x%zx) < val_sz_sz (%zd/0x%zx)\n", am->size, am->size, off, off, val_sz_sz, val_sz_sz);
                return AMOEBA_ERR_DATA;
            }
            {
                uint16_t v;
                memcpy(&v, &am->data[off], sizeof(v));
                val_sz = v;
            }
            break;
        case TYPE_LRG:
            val_sz_sz = sizeof(uint32_t);
            if ((am->size - off) < val_sz_sz) {
                ERROR("am->size (%zu/0x%zx) - off (%zu/0x%zx) < val_sz_sz (%zd/0x%zx)\n", am->size, am->size, off, off, val_sz_sz, val_sz_sz);
                return AMOEBA_ERR_DATA;
            }
            {
                uint32_t v;
                memcpy(&v, &am->data[off], sizeof(v));
                val_sz = v;
            }
            break;
        default:
            ERROR("invalid type @ %zd/0x%zx: 0x%02x\n", off, off, type);
            return AMOEBA_ERR_DATA;
    }

    if (size)
        *size = val_sz;
    if (size_size)
        *size_size = val_sz_sz;

    return 0;
}

#ifndef NDEBUG
int amoeba_memsize(struct amoeba *am, size_t *size)
{
    if (!am || !size)
        return AMOEBA_ERR_ARG;

    *size = sizeof(*am) + am->size;
    return 0;
}
#endif
