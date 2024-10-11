#include "amoeba.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#ifndef NDEBUG
#include <stdio.h>
#define ERROR(_f, ...) fprintf(stderr, "%s:%d:" _f, __FILE__, __LINE__, ##__VA_ARGS__)
#else
#define ERROR(_f, ...)
#endif

#define SIGNATURE       0xC8C8

#define TYPE_0BYTE      0
#define TYPE_1BYTE      1
#define TYPE_2BYTE      2
#define TYPE_4BYTE      3
#define TYPE_8BYTE      4
#define TYPE_SML        5
#define TYPE_MED        6
#define TYPE_LRG        7

#define MAX_ID          0xFFF8

#define MAX_SIZE_SML    0x100
#define MAX_SIZE_MED    0x10000
#define MAX_SIZE_LRG    0x100000000

struct amoeba
{
    size_t size;
    uint8_t data[0];
};

static inline void * array_end(void *arr, size_t len) { return (void *)((uintptr_t)arr + len); }

typedef uint16_t tag;

static inline void tag_set(tag *t, uint8_t type, uint16_t id) { *t = ((type & 0x7) << 13) | (id & 0x1FFF); }
static inline uint8_t tag_get_type(tag t) { return (uint8_t)(t >> 13); }
static inline uint16_t tag_get_id(tag t) { return (uint16_t)(t & 0x1FFF); }
static int get_tlv(struct amoeba *am, uint16_t id, tag **t_out, void **val, size_t *size, size_t *size_size);
static int get_tlv_size(struct amoeba *am, tag *t, size_t *size, size_t *size_size);

int amoeba_alloc(struct amoeba **am)
{
    if (!am || *am)
        return EINVAL;

    if (!(*am = malloc(sizeof(**am))))
        return ENOMEM;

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
    tag *t;
    size_t alloc_size = sizeof(*t);
    uint8_t *val_ptr;

    if (!am)
        return EINVAL;

    if ((rc = amoeba_get(*am, id, NULL, NULL)) != ENOENT)
        return rc;

    if ((size == 0 && val) || (size > 0 && !val) || size > MAX_SIZE_LRG)
        return EINVAL;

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
    else if (size <= 4) {
        type = TYPE_4BYTE;
        alloc_size += 4;
    }
    else if (size <= 8) {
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

    alloc_size += (*am)->size;

    if (!(*am = realloc(*am, sizeof(**am) + alloc_size)))
        return ENOMEM;

    t = (typeof(t)) ((uintptr_t) &(*am)->data + (*am)->size);
    tag_set(t, type, id);
    (*am)->size = alloc_size;

    val_ptr = (typeof(val_ptr)) ((uintptr_t) t + sizeof(*t));

    if (type == TYPE_SML) {
        *val_ptr = (uint8_t) size;
        val_ptr += 1;
    }
    else if (type == TYPE_MED) {
        uint16_t *val_size_ptr = (uint16_t *) val_ptr;
        *val_size_ptr = (typeof(*val_size_ptr)) size;
        val_ptr += sizeof(*val_size_ptr);
    }
    else if (type == TYPE_LRG) {
        uint32_t *val_size_ptr = (uint32_t *) val_ptr;
        *val_size_ptr = (typeof(*val_size_ptr)) size;
        val_ptr += sizeof(*val_size_ptr);
    }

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
    tag *t;
    void *data;
    size_t len, len_sz;

    if (!am)
        return EINVAL;

    if ((rc = get_tlv(*am, id, &t, &data, &len, &len_sz)) != 0)
        return rc;

    void *am_end = array_end((void *)&(*am)->data[0], (*am)->size);
    void *tlv_end = array_end(t, sizeof(*t) + len_sz + len);
    if (tlv_end < am_end)
        memmove(t, tlv_end, (size_t)((uintptr_t)am_end - (uintptr_t)tlv_end));

    (*am)->size -= sizeof(tag) + len_sz + len;
    if (!(*am = realloc(*am, sizeof(**am) + (*am)->size)))
        return ENOMEM;

    return 0;
}

static int get_tlv(struct amoeba *am, uint16_t id, tag **t_out, void **val, size_t *size, size_t *size_size)
{
    int rc;
    tag *t;
    size_t off, val_sz, val_sz_sz;
    uint16_t tid;

    if (!am || id > MAX_ID)
        return EINVAL;

    off = 0;
    while (off < am->size) {
        t = (typeof(t)) ((uintptr_t) &am->data[off]);
        off += sizeof(*t);
        tid = tag_get_id(*t);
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

    return ENOENT;
}

static int get_tlv_size(struct amoeba *am, tag *t, size_t *size, size_t *size_size)
{
    size_t val_sz, val_sz_sz, off;
    uint8_t type;

    if (!am || !t || (!size && !size_size))
        return EINVAL;

    off = (size_t)((uintptr_t)t + sizeof(*t) - (uintptr_t)&am->data[0]);
    type = tag_get_type(*t);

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
                return EBADFD;
            }
            val_sz_sz = sizeof(uint8_t);
            val_sz = am->data[off];
            break;
        case TYPE_MED:
            val_sz_sz = sizeof(uint16_t);
            if ((am->size - off) < val_sz_sz) {
                ERROR("am->size (%zu/0x%zx) - off (%zu/0x%zx) < val_sz_sz (%zd/0x%zx)\n", am->size, am->size, off, off, val_sz_sz, val_sz_sz);
                return EBADFD;
            }
            val_sz = *((uint16_t*) &am->data[off]);
            break;
        case TYPE_LRG:
            val_sz_sz = sizeof(uint32_t);
            if ((am->size - off) < val_sz_sz) {
                ERROR("am->size (%zu/0x%zx) - off (%zu/0x%zx) < val_sz_sz (%zd/0x%zx)\n", am->size, am->size, off, off, val_sz_sz, val_sz_sz);
                return EBADFD;
            }
            val_sz = *((uint32_t*) &am->data[off]);
            break;
        default:
            ERROR("invalid type @ %zd/0x%zx: 0x%02x\n", off, off, type);
            return EBADFD;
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
        return EINVAL;

    *size = sizeof(*am) + am->size;
    return 0;
}
#endif
