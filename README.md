# amoeba

[![CI](https://github.com/robobrobro/amoeba/actions/workflows/ci.yml/badge.svg)](https://github.com/robobrobro/amoeba/actions/workflows/ci.yml)
[![Coverage](https://img.shields.io/endpoint?url=https%3A%2F%2Frobobrobro.github.io%2Famoeba%2Fcoverage.json)](https://robobrobro.github.io/amoeba/coverage/)
[![Docs](https://img.shields.io/badge/docs-API-blue)](https://robobrobro.github.io/amoeba/)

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
int amoeba_decode(const void *buf, size_t len, struct amoeba **am);
int amoeba_encode(struct amoeba *am, int flags, void **buf, size_t *len);
int amoeba_set(struct amoeba *am, uint16_t id, void *val, size_t size);
int amoeba_get(struct amoeba *am, uint16_t id, void **val, size_t *size);
```

`struct amoeba`

* `struct tag *first, *last` (but are these even needed?)
* `size_t size`

`struct tag`

* `uint16_t type : 3`
* `uint16_t id : 13`

```
int amoeba_add(struct amoeba **am, uint16_t id, void *val, size_t size);
```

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

## Building

Requires [Meson](https://mesonbuild.com) and Ninja, plus a C compiler. Windows builds are
cross-compiled with `mingw-w64`.

| Variant | Setup |
| ------- | ----- |
| Linux debug | `meson setup build/debug --buildtype=debug -Db_coverage=true` |
| Linux release | `meson setup build/release --buildtype=release -Db_ndebug=true` |
| Windows debug | `meson setup build/win-debug --cross-file cross/x86_64-w64-mingw32.txt --buildtype=debug` |
| Windows release | `meson setup build/win-release --cross-file cross/x86_64-w64-mingw32.txt --buildtype=release -Db_ndebug=true` |

Then build with `meson compile -C <dir>` and clean with `ninja -C <dir> clean`.

### Unit Tests

Unit tests are built for native (Linux) targets only. Run them with `meson test -C <dir>`.

### Code Coverage

Configure a build with `-Db_coverage=true`, run the tests, then generate a report with
`ninja -C <dir> coverage-text` (or `coverage-html`, `coverage-xml`). Reports are written to
`<dir>/meson-logs`. This requires `gcovr` and `lcov`, and the build must use GCC
(`CC=gcc meson setup ...`); coverage reports from Clang builds are currently empty or fail.

### Documentation

API docs are generated with Sphinx, Doxygen, Breathe and the Read the Docs theme. With those
installed (`pip install sphinx breathe sphinx_rtd_theme`), run `ninja -C <dir> docs`. The HTML is
written to `<dir>/doc/html`. The target is skipped automatically if the tools are missing; use
`-Ddocs=enabled` to make that an error.

## Continuous Integration

GitHub Actions (`.github/workflows/ci.yml`) builds all four variants (Linux and Windows, debug and
release), runs the unit tests, and generates coverage and API docs. Pushes to `master` publish
the [API docs](https://robobrobro.github.io/amoeba/) and the
[coverage report](https://robobrobro.github.io/amoeba/coverage/) to GitHub Pages.
