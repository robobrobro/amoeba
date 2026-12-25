#ifndef AMOEBA_H
#define AMOEBA_H

#include <stddef.h>
#include <stdint.h>

struct amoeba;
struct amoeba_iter;

#define AMOEBA_OK           0   ///< Returned from any function on success
#define AMOEBA_STOP         1   ///< Returned from @p amoeba_iterate() when iteration is complete
#define AMOEBA_ERR_ARG      -1  ///< Invalid arg(s)
#define AMOEBA_ERR_DATA     -2  ///< Invalid data
#define AMOEBA_ERR_CRC      -3  ///< Invalid CRC
#define AMOEBA_ERR_DNE      -4  ///< Does not exist
#define AMOEBA_ERR_MEM      -5  ///< Memory allocation failure
#define AMOEBA_ERR_SIG      -6  ///< Invalid signature
#define AMOEBA_ERR_SZ       -7  ///< Invalid size (input data or amoeba header)
#define AMOEBA_ERR_TRUNC    -8  ///< Input data truncated
#define AMOEBA_ERR_EXISTS   -9  ///< An item with that ID already exists
#define AMOEBA_ERR_VER      -10 ///< Unsupported format version or header flag

/**
 * @brief Allocate an amoeba
 * @param[out] am Allocated amoeba stored in this parameter
 * @returns @p AMOEBA_OK on success; @p AMOEBA_ERR_* otherwise
 */
int amoeba_alloc(struct amoeba **am);
/**
 * @brief Free an amoeba
 * @param[in] am Amoeba to free
 */
void amoeba_free(struct amoeba *am);
/**
 * @brief Add an item to an amoeba
 * @param[in,out] am Amoeba to add to
 * @param[in] id Unique ID of item
 * @param[in] val Pointer to item value/data
 * @param[in] size Size, in bytes, of @p val
 * @returns @p AMOEBA_OK on success; @p AMOEBA_ERR_EXISTS if an item with @p id
 * is already present (the existing item is left unchanged); @p AMOEBA_ERR_ARG
 * if @p size is 4 GiB or more; @p AMOEBA_ERR_SZ if the items would no longer fit
 * in the 32-bit size of the encoded form; @p AMOEBA_ERR_* otherwise. On error
 * @p am is unchanged
 */
int amoeba_add(struct amoeba **am, uint16_t id, void *val, size_t size);
/**
 * @brief Get an item from an amoeba
 * @param[in] am Amoeba from which to get an item
 * @param[in] id Unique ID of item
 * @param[out] val Pointer to item value/data
 * @param[out] size Size, in bytes, of @p val
 * @returns @p AMOEBA_OK on success; @p AMOEBA_ERR_* otherwise
 */
int amoeba_get(struct amoeba *am, uint16_t id, void **val, size_t *size);
/**
 * @brief Delete an item from an amoeba
 * @param[in] am Amoeba from which to delete an item
 * @param[in] id Unique ID of item
 * @returns @p AMOEBA_OK on success; @p AMOEBA_ERR_* otherwise
 */
int amoeba_del(struct amoeba **am, uint16_t id);
/**
 * @brief Iterate items in an amoeba
 *
 * The first call creates an iterator, storing it in @p iter.
 * Subsequent calls advance the iterator. When iteration completes
 * (@p AMOEBA_STOP) the iterator is freed and @p *iter is set to NULL. To stop
 * early, or after an error, free it with @p amoeba_iter_free().
 *
 * An iterator refers to the contents of @p am: adding or deleting an item, or
 * freeing @p am, invalidates every iterator of it. Do not use an invalidated
 * iterator, other than to pass it to @p amoeba_iter_free().
 * @param[in] am Amoeba to iterate
 * @param[in,out] iter Iterator of @p am, which can be passed to @p amoeba_iter_get
 * to retrieve the current item
 * @returns
 *  @p AMOEBA_OK when there are more items to iterate
 *  @p AMOEBA_STOP when iteration is complete
 *  @p AMOEBA_ERR_* when an error occurs
 */
int amoeba_iterate(struct amoeba *am, struct amoeba_iter **iter);
/**
 * @brief Free an iterator that is no longer needed
 *
 * Needed only when iteration stops before @p amoeba_iterate() returns
 * @p AMOEBA_STOP, which frees the iterator itself. Safe on an invalidated
 * iterator.
 * @param[in] iter Iterator to free; may be NULL
 */
void amoeba_iter_free(struct amoeba_iter *iter);
/**
 * @brief Decode an amoeba from a buffer
 * @param[in] buf Buffer containing encoded amoeba; it is not modified and has
 * no alignment requirement. It may be in either byte order; the items are
 * converted to the host's: tags, lengths, and the values of the 2, 4 and 8 byte
 * types, which are taken to be integers. Other values are never converted.
 * @param[in] len Size, in bytes, of @p buf
 * @param[out] am Decoded amoeba; must point to NULL, as for @p amoeba_alloc()
 * @returns @p AMOEBA_OK on success; @p AMOEBA_ERR_ARG if @p *am is not NULL;
 * @p AMOEBA_ERR_VER if the format version or a header flag is not supported; @p AMOEBA_ERR_DATA if an item runs past the end of the data or
 * an ID appears twice; @p AMOEBA_ERR_* otherwise. @p am is only written on
 * success.
 */
int amoeba_decode(const void *buf, size_t len, struct amoeba **am);
/**
 * @brief Encode an amoeba to a buffer, in the host's byte order
 * @param[in] am Amoeba to encode
 * @param[out] buf Buffer to contain encoded amoeba
 * @param[out] len Size, in bytes, of @p buf
 * @returns @p AMOEBA_OK on success; @p AMOEBA_ERR_* otherwise
 */
int amoeba_encode(struct amoeba *am, void **buf, size_t *len);
/**
 * @brief Get an item from an amoeba at the iterator's position
 * @param[in] iter Iterator for an amoeba from which to get an item
 * @param[out] id Unique ID of item
 * @param[out] val Pointer to item value/data
 * @param[out] size Size, in bytes, of @p val
 * @returns @p AMOEBA_OK on success; @p AMOEBA_ERR_* otherwise
 */
int amoeba_iter_get(struct amoeba_iter *iter, uint16_t *id, void **val, size_t *size);

#ifndef NDEBUG
/**
 * @brief Get the size, in bytes, of the amoeba in memory
 * @param[in] am Amoeba to get the size of
 * @param[out] size Size, in bytes, of @p am in memory
 * @returns @p AMOEBA_OK on success; @p AMOEBA_ERR_* otherwise
 */
int amoeba_memsize(struct amoeba *am, size_t *size);
#endif

#endif /* AMOEBA_H */
