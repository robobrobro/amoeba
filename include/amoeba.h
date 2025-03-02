#ifndef AMOEBA_H
#define AMOEBA_H

#include <stddef.h>
#include <stdint.h>

struct amoeba;
struct amoeba_iter;

#define AMOEBA_OK           0
#define AMOEBA_STOP         1   // stop iterating
#define AMOEBA_ERR_ARG      -1  // invalid arg(s)
#define AMOEBA_ERR_DATA     -2  // invalid data
#define AMOEBA_ERR_CRC      -3  // invalid crc
#define AMOEBA_ERR_DNE      -4  // does not exist
#define AMOEBA_ERR_MEM      -5  // memory allocation failure
#define AMOEBA_ERR_SIG      -6  // invalid signature
#define AMOEBA_ERR_SZ       -7  // invalid size (input data or amoeba header)
#define AMOEBA_ERR_TRUNC    -8  // input data truncated

int amoeba_alloc(struct amoeba **am);
void amoeba_free(struct amoeba *am);
int amoeba_add(struct amoeba **am, uint16_t id, void *val, size_t size);
int amoeba_get(struct amoeba *am, uint16_t id, void **val, size_t *size);
int amoeba_del(struct amoeba **am, uint16_t id);
int amoeba_iterate(struct amoeba *am, struct amoeba_iter **iter);
int amoeba_decode(void *buf, size_t len, struct amoeba **am);
int amoeba_encode(struct amoeba *am, void **buf, size_t *len);

int amoeba_iter_get(struct amoeba_iter *iter, uint16_t *id, void **val, size_t *size);

#ifndef NDEBUG
int amoeba_memsize(struct amoeba *am, size_t *size);
#endif

#endif /* AMOEBA_H */
