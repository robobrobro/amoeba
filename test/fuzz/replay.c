/*
 * Runs fuzz_decode.c's harness without libFuzzer: every file in a corpus
 * directory once, then a fixed number of randomly mutated copies of them. The
 * mutations are the same on every run, so a failure can be reproduced.
 *
 * Unlike libFuzzer this works with any compiler and on any target, including
 * ones that can only run under an emulator, such as big-endian ones in CI.
 *
 * Usage: fuzz_replay <corpus directory> [mutations (default 20000)]
 */
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#define MAX_FILES   512
#define MAX_LEN     4096

static uint8_t seeds[MAX_FILES][MAX_LEN];
static size_t seed_lens[MAX_FILES];

static uint64_t state = 88172645463325252ull;

static uint64_t next_random(void)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

static void mutate(uint8_t *buf, size_t *len)
{
    int count = 1 + (int)(next_random() % 4);

    for (int i = 0; i < count; i++) {
        switch (next_random() % 4) {
        case 0:     // flip a bit
            if (*len)
                buf[next_random() % *len] ^= (uint8_t)(1u << (next_random() % 8));
            break;
        case 1:     // replace a byte
            if (*len)
                buf[next_random() % *len] = (uint8_t)next_random();
            break;
        case 2:     // cut the end off
            if (*len > 1)
                *len -= 1 + next_random() % (*len / 2 + 1);
            break;
        default:    // append a byte
            if (*len < MAX_LEN)
                buf[(*len)++] = (uint8_t)next_random();
            break;
        }
    }
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "usage: %s <corpus directory> [mutations]\n", argv[0]);
        return 2;
    }
    long mutations = argc == 3 ? atol(argv[2]) : 20000;

    DIR *dir = opendir(argv[1]);
    if (!dir) {
        perror(argv[1]);
        return 2;
    }

    int files = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) && files < MAX_FILES) {
        if (entry->d_name[0] == '.')
            continue;

        char path[4096];
        snprintf(path, sizeof(path), "%s/%s", argv[1], entry->d_name);
        FILE *f = fopen(path, "rb");
        if (!f) {
            perror(path);
            return 2;
        }
        seed_lens[files] = fread(seeds[files], 1, MAX_LEN, f);
        fclose(f);

        LLVMFuzzerTestOneInput(seeds[files], seed_lens[files]);
        files++;
    }
    closedir(dir);

    if (files == 0) {
        fprintf(stderr, "%s: no corpus files\n", argv[1]);
        return 2;
    }

    static uint8_t buf[MAX_LEN + 8];
    for (long i = 0; i < mutations; i++) {
        int pick = (int)(next_random() % (uint64_t)files);
        size_t len = seed_lens[pick];
        memcpy(buf, seeds[pick], len);
        mutate(buf, &len);
        LLVMFuzzerTestOneInput(buf, len);
    }

    printf("replayed %d corpus files and %ld mutated inputs\n", files, mutations);
    return 0;
}
