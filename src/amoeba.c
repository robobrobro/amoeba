#include "amoeba.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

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

typedef uint16_t tag;

static inline void tag_set(tag *t, uint8_t type, uint16_t id) { *t = ((type & 0x7) << 13) | (id & 0x1FFF); }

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
    uint8_t type;
    tag *t;
    size_t alloc_size = sizeof(*t);
    uint8_t *val_ptr;

    if (!am || !(*am) || id > MAX_ID || (size == 0 && val) || (size > 0 && !val) || size > MAX_SIZE_LRG)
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
        *val_ptr = (typeof(*val_size_ptr)) size;
        val_ptr += sizeof(*val_size_ptr);
    }
    else if (type == TYPE_LRG) {
        uint32_t *val_size_ptr = (uint32_t *) val_ptr;
        *val_ptr = (typeof(*val_size_ptr)) size;
        val_ptr += sizeof(*val_size_ptr);
    }

    memcpy((void *) val_ptr, val, size);

    return 0;
}
