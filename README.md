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

### Byte order

The header has a flags byte (the byte after the minor version), and its lowest bit says which byte
order the encoding's multi-byte fields are in: `0` little-endian, `1` big-endian. Those fields are
the header's CRC and size, each `2`-byte tag, and the `2`- and `4`-byte lengths. The library writes
the host's byte order and reads either, converting other-order data to the host's while decoding,
so an encoding is the same on every machine of the same byte order and any machine can read any
encoding. The other `7` flag bits are reserved, and a decoder rejects an encoding that sets one
(`AMOEBA_ERR_VER`).

The values of the `2`-, `4`- and `8`-byte types are taken to be integers (or floats) and change byte
order too, so a value added from a `uint32_t` reads back as the same `uint32_t` on any host. The
type is chosen by size alone, so any value of exactly `2`, `4` or `8` bytes is treated this way,
including bytes that are not a number (an IPv4 address, say). To keep such a value as it is, store
it with a length (pad it to another size) or encode it as a number. Values of other sizes are
arbitrary bytes and are never converted, so a caller that stores integers in them must choose a
byte order itself.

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
* `len` of `0`, `1`, `2`, `4` or `8` -> fixed-width type: `am->size += sizeof(struct tag) + len`
* `len` of `3`, `5`, `6`, `7` or `9 <= len < 256` -> `am->size += sizeof(struct tag) + 1 + len`
* `256 <= len < 2^16` -> `am->size += sizeof(struct tag) + 2 + len`
* `2^16 <= len <= 2^32` -> `am->size += sizeof(struct tag) + 4 + len`
* `realloc(am, am->size)`
* `struct *tag = (uintptr_t) am + old size`
* `tag->type, tag->id = type, id`
* `memcpy((void *) (uintptr_t) tag + sizeof(*tag), data, len)`
* `am->last = tag`

## Building

Requires [Meson](https://mesonbuild.com) 1.1 or newer, Ninja, a C compiler and Python 3 (the Python
binding's tests always run with the unit tests). Windows builds are cross-compiled with `mingw-w64`.

| Variant | Setup |
| ------- | ----- |
| Linux debug | `meson setup build/debug --buildtype=debug -Db_coverage=true` |
| Linux release | `meson setup build/release --buildtype=release -Db_ndebug=true` |
| Windows debug | `meson setup build/win-debug --cross-file cross/x86_64-w64-mingw32.txt --buildtype=debug` |
| Windows release | `meson setup build/win-release --cross-file cross/x86_64-w64-mingw32.txt --buildtype=release -Db_ndebug=true` |

Then build with `meson compile -C <dir>` and clean with `ninja -C <dir> clean`.

### Unit Tests

Unit tests are built for native (Linux) targets only. Run them with `meson test -C <dir>`.

### Sanitizers and Fuzzing

Build with AddressSanitizer and UBSan, and with the libFuzzer harness for `amoeba_decode`
(`test/fuzz`), using Clang:

```sh
CC=clang meson setup build/fuzz -Db_sanitize=address,undefined -Db_lundef=false -Dfuzzer=enabled
meson compile -C build/fuzz
meson test -C build/fuzz --suite unit --suite fuzz   # the Python tests need a sanitized Python
mkdir -p fuzz-new && build/fuzz/test/fuzz/fuzz_decode -max_len=4096 fuzz-new test/fuzz/corpus
```

`meson test` replays the seed corpus in `test/fuzz/corpus` once. The fuzzer keeps the inputs it
finds in the first directory, so add any that exposed a bug to the corpus.

The harness also builds without libFuzzer as `fuzz_replay`, which replays the corpus and a fixed
set of mutations of it. It is part of every `meson test` run, with any compiler.

### Big-Endian

The tests run on a big-endian target, the 64-bit IBM Z (s390x), under QEMU's user-mode emulator.
On Debian or Ubuntu:

```sh
sudo apt install gcc-s390x-linux-gnu libc6-dev-s390x-cross qemu-user
meson setup build/s390x --cross-file cross/s390x-linux-gnu.txt
meson compile -C build/s390x
meson test -C build/s390x
```

A cross build runs the unit tests and the fuzz replay when its cross file has an `exe_wrapper`; the
Windows one has none, so it only builds.

### Code Coverage

Configure a build with `-Db_coverage=true`, run the tests, then generate a report with
`ninja -C <dir> coverage-text` (or `coverage-html`, `coverage-xml`). Reports are written to
`<dir>/meson-logs`. Only the library (`src/`) is measured: the unit tests and benchmarks are built
without coverage instrumentation. This requires `gcovr` and `lcov`, and the build must use GCC
(`CC=gcc meson setup ...`); coverage reports from Clang builds are currently empty or fail.

### Documentation

API docs are generated with Sphinx, Doxygen, Breathe and the Furo theme. With those
installed (`pip install sphinx breathe furo`), run `ninja -C <dir> docs`. The HTML is
written to `<dir>/doc/html`. The target is skipped automatically if the tools are missing; use
`-Ddocs=enabled` to make that an error.

### Benchmarks

`bench/bench.c` measures adding, deleting, iterating, encoding (serialization) and decoding
(deserialization) for 10 to 8000 items with 8 and 1024 byte values. It is built for native
targets only and is not part of `meson test`. Use a release build for meaningful numbers:

```
meson setup build/release --buildtype=release -Db_ndebug=true
meson compile -C build/release
meson test -C build/release --benchmark --verbose   # or run build/release/bench/bench_amoeba
```

Each result is the fastest of 5 repetitions, in nanoseconds per item. Sample results (GCC 14,
1 vCPU cloud VM; absolute numbers vary by machine), 8 byte values:

| Items | add | delete | iterate | encode | decode |
| ----: | --: | -----: | ------: | -----: | -----: |
| 10    | 29 ns | 23 ns | 12 ns | 114 ns | 111 ns |
| 100   | 127 ns | 27 ns | 9 ns | 98 ns | 99 ns |
| 1000  | 1048 ns | 745 ns | 8 ns | 99 ns | 99 ns |
| 8000  | 8640 ns | 16232 ns | 8 ns | 99 ns | 101 ns |

* `add` and `delete` cost grows with the number of items: each add scans the existing items
  to reject duplicate IDs and reallocates, and each delete scans and shifts the following
  data. Building an amoeba of `n` items is therefore `O(n^2)`.
* `iterate` is constant per item.
* `encode` and `decode` are linear and run at roughly 90-100 MiB/s, bounded by the bitwise
  CRC-32 in `src/crc32.c`.

## Python Binding

`python/amoeba` is a Python 3 package that wraps the shared library with `ctypes`, so it needs no
compiler or extra Python packages. An `Amoeba` maps integer IDs (0 to 8191) to `bytes`:

```python
from amoeba import Amoeba

with Amoeba() as am:
    am.add(1, b"\x2a")
    am.add(2, b"hello world")
    am.get(2)            # b"hello world"
    am.items()           # [(1, b"*"), (2, b"hello world")]
    data = am.encode()   # serialized bytes

with Amoeba.decode(data) as am:
    del am[1]
    2 in am              # True
```

Missing IDs raise `KeyError`, invalid or duplicate IDs raise `ValueError`, and library errors
(for example a bad CRC when decoding) raise `amoeba.AmoebaError`, whose `code` is one of the
`amoeba.ERR_*` constants.

The shared library is built with the rest of the project (`libamoeba.so`, `libamoeba.dylib` or
`amoeba.dll`). The package finds it through the `AMOEBA_LIBRARY` environment variable, next to the
package, or on the system library path. Put `python/` on `PYTHONPATH` to import it. The tests run
as part of `meson test`, and the API is documented in the generated HTML docs (`ninja docs`)
under "Python binding".

## Continuous Integration

GitHub Actions (`.github/workflows/ci.yml`) builds all four variants (Linux and Windows, debug and
release), runs the unit tests, runs them again under AddressSanitizer and UBSan with a one minute
fuzzing run, runs them on a big-endian target (s390x under QEMU), and generates coverage and API
docs. Pushes to `master` publish
the [API docs](https://robobrobro.github.io/amoeba/) and the
[coverage report](https://robobrobro.github.io/amoeba/coverage/) to GitHub Pages.
