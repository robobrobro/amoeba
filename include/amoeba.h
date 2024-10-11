#ifndef AMOEBA_H
#define AMOEBA_H

#include <stddef.h>
#include <stdint.h>

struct amoeba;

int amoeba_alloc(struct amoeba **am);
void amoeba_free(struct amoeba *am);
int amoeba_add(struct amoeba **am, uint16_t id, void *val, size_t size);
int amoeba_get(struct amoeba *am, uint16_t id, void **val, size_t *size);
int amoeba_del(struct amoeba **am, uint16_t id);
int amoeba_iter(struct amoeba *am, void *pos, uint16_t *id, void **val, size_t **size);
int amoeba_decode(const void *buf, size_t len, struct amoeba **am);
int amoeba_encode(struct amoeba *am, int flags, void **buf, size_t *len);

#ifndef NDEBUG
int amoeba_memsize(struct amoeba *am, size_t *size);
#endif

#endif /* AMOEBA_H */
