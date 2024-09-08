# amoeba

* portable type-length-value data format and C library
* flexible enough that format never has to change 
* supports C to Python interface over network via serialization  
* JSON `<->` binary
* `2` byte tag comprised of `3` bit type and `13` bit ID
* depending on type size of data may follow
* followed by data

## Design

| Type Value | Description |
| ---------- | ----------- |
| `0`        | `0`-byte (no data to follow) |
| `1`        | `1`-byte (`1` byte data immediately follows) |
| `2`        | `2`-byte |
| `3`        | `4`-byte |
| `4`        | `8`-byte |
| `5`        | `1`-`256` byte (`1` byte length immediately follows, then data of that length) |
| `6`        | `1`-`65536` (`2` byte length) |
| `7`        | `1`-`2^32` (`4` byte length) |

Serialized format should have header composed of

* `2`-byte magic + flag value - `15` bits for magic, `1` for compressed (with `zstd`) flag
* `4`-byte CRC-32 if flag set (including this header)
* `4`-byte uncompressed size if flag set

```c
int amoeba_decode(const void *buf, size_t len, struct tlv **t)
int amoeba_encode(const struct tlv *t, int flags, void **buf, size_t *len)
int amoeba_set(struct tlv *t, uint16_t id, void *val, size_t size)
int amoeba_get(const struct tlv *t, uint16_t id, void *val, size_t size)
```

`struct amoeba`

* `struct tag *first, *last` (but are these even needed?)
* `size_t size`

`struct tag`

* `uint16_t type : 3`
* `uint16_t id : 13`

`int amoeba_add(struct amoeba *am, ...)`

* var args expects triples of `id`, `val`, `len`
* `id` too big -> `EINVAL`
* `len < 3 ? am->size += sizeof(struct tag) + len`
* `3 <= len <= 4 ? am->size += sizeof(struct tag) + 4`
* `5 <= len <= 8 ? am->size += sizeof(struct tag) + 8`
* `9 <= len <= 256 ? am->size += sizeof(struct tag) + 1 + len`
* `256 < len <= 2^16 ? am->size += sizeof(struct tag) + 2 + len`
* `2^16 < len <= 2^32 ? am->size += sizeof(struct tag) + 4 + len`
* `realloc(am, am->size)`
* `struct *tag = (uintptr_t) am + old size`
* `tag->type, tag->id = type, id`
* `memcpy((void *) (uintptr_t) tag + sizeof(*tag), data, len)`
* `am->last = tag`

`int amoeba_del`

`int amoeba_get(struct amoeba *am, ...)`

* variable args are tuples of `id`, value pointer, size of value buffer

## Building

To build, install Docker and Scuba and execute one of the Scuba aliases, e.g. `scuba build`.

See `.scuba.yml` for a list of supported aliases and build targets.

### Unit Tests

Unit tests are compiled and run during every debug build. Code coverage is generated, but the
data gets corrupted on subsequent runs, so the build tree must be cleaned between builds with
`scuba clean`.
