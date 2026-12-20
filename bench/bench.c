/*
 * Micro-benchmarks for the amoeba library: add, delete, iterate, encode
 * (serialize) and decode (deserialize).
 *
 * Each benchmark is repeated and the fastest repetition is reported, which
 * filters out scheduling noise. Setup work is excluded from the timing.
 * Build in release mode for meaningful numbers.
 */
#define _POSIX_C_SOURCE 200809L

#include "amoeba.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define REPS 5

/// Defeats dead-code elimination: every benchmark folds its results into this.
static volatile uint64_t sink;

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

static void die(const char *what, int rc)
{
    fprintf(stderr, "bench: %s failed (%d)\n", what, rc);
    exit(1);
}

#define CHECK(_expr) do { int _rc = (_expr); if (_rc != AMOEBA_OK) die(#_expr, _rc); } while (0)

static void report(const char *op, size_t items, size_t val_size, uint64_t best_ns, size_t bytes)
{
    double ns_per_item = (double)best_ns / (double)items;
    double mb_per_s = bytes ? (double)bytes / ((double)best_ns / 1e9) / (1024.0 * 1024.0) : 0.0;

    printf("%-8s %8zu %8zu %12.1f", op, items, val_size, ns_per_item);
    if (bytes)
        printf(" %12.1f", mb_per_s);
    else
        printf(" %12s", "-");
    printf("\n");
}

/// Build an amoeba of @p n items, each holding @p val_size bytes
static struct amoeba *populate(size_t n, size_t val_size, const uint8_t *val)
{
    struct amoeba *am = NULL;

    CHECK(amoeba_alloc(&am));
    for (size_t i = 0; i < n; i++)
        CHECK(amoeba_add(&am, (uint16_t)i, (void *)val, val_size));

    return am;
}

static void bench_add(size_t n, size_t val_size, const uint8_t *val)
{
    uint64_t best = UINT64_MAX;

    for (int r = 0; r < REPS; r++) {
        struct amoeba *am = NULL;
        CHECK(amoeba_alloc(&am));

        uint64_t start = now_ns();
        for (size_t i = 0; i < n; i++)
            CHECK(amoeba_add(&am, (uint16_t)i, (void *)val, val_size));
        uint64_t elapsed = now_ns() - start;

        sink += (uint64_t)(uintptr_t)am;
        amoeba_free(am);
        if (elapsed < best)
            best = elapsed;
    }

    report("add", n, val_size, best, n * val_size);
}

static void bench_del(size_t n, size_t val_size, const uint8_t *val)
{
    uint64_t best = UINT64_MAX;

    for (int r = 0; r < REPS; r++) {
        struct amoeba *am = populate(n, val_size, val);

        uint64_t start = now_ns();
        for (size_t i = 0; i < n; i++)
            CHECK(amoeba_del(&am, (uint16_t)i));
        uint64_t elapsed = now_ns() - start;

        sink += (uint64_t)(uintptr_t)am;
        amoeba_free(am);
        if (elapsed < best)
            best = elapsed;
    }

    report("delete", n, val_size, best, n * val_size);
}

static void bench_iterate(size_t n, size_t val_size, const uint8_t *val)
{
    struct amoeba *am = populate(n, val_size, val);
    uint64_t best = UINT64_MAX;

    for (int r = 0; r < REPS; r++) {
        struct amoeba_iter *iter = NULL;
        uint64_t sum = 0;

        uint64_t start = now_ns();
        int rc = amoeba_iterate(am, &iter);
        while (rc == AMOEBA_OK) {
            uint16_t id;
            void *data = NULL;
            size_t size = 0;
            CHECK(amoeba_iter_get(iter, &id, &data, &size));
            sum += id + size;
            rc = amoeba_iterate(am, &iter);
        }
        uint64_t elapsed = now_ns() - start;

        if (rc != AMOEBA_STOP)
            die("amoeba_iterate", rc);

        sink += sum;
        if (elapsed < best)
            best = elapsed;
    }

    report("iterate", n, val_size, best, 0);
    amoeba_free(am);
}

static void bench_encode_decode(size_t n, size_t val_size, const uint8_t *val)
{
    struct amoeba *am = populate(n, val_size, val);
    uint64_t best_enc = UINT64_MAX, best_dec = UINT64_MAX;
    size_t len = 0;

    for (int r = 0; r < REPS; r++) {
        void *buf = NULL;

        uint64_t start = now_ns();
        CHECK(amoeba_encode(am, &buf, &len));
        uint64_t elapsed = now_ns() - start;
        if (elapsed < best_enc)
            best_enc = elapsed;

        struct amoeba *decoded = NULL;
        start = now_ns();
        CHECK(amoeba_decode(buf, len, &decoded));
        elapsed = now_ns() - start;
        if (elapsed < best_dec)
            best_dec = elapsed;

        sink += (uint64_t)(uintptr_t)decoded + len;
        amoeba_free(decoded);
        free(buf);
    }

    report("encode", n, val_size, best_enc, len);
    report("decode", n, val_size, best_dec, len);
    amoeba_free(am);
}

int main(void)
{
    /* Item IDs are 13 bits in the tag, so stay below 8192 items */
    static const size_t counts[] = { 10, 100, 1000, 8000 };
    static const size_t val_sizes[] = { 8, 1024 };
    uint8_t val[1024];

    for (size_t i = 0; i < sizeof(val); i++)
        val[i] = (uint8_t)i;

    printf("%-8s %8s %8s %12s %12s\n", "op", "items", "val_size", "ns/item", "MiB/s");

    for (size_t v = 0; v < sizeof(val_sizes) / sizeof(*val_sizes); v++) {
        for (size_t c = 0; c < sizeof(counts) / sizeof(*counts); c++) {
            size_t n = counts[c], sz = val_sizes[v];

            bench_add(n, sz, val);
            bench_del(n, sz, val);
            bench_iterate(n, sz, val);
            bench_encode_decode(n, sz, val);
        }
    }

    return 0;
}
