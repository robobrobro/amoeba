# libFuzzer harness for amoeba_decode (see fuzz_decode.c). Needs clang: build with
#   CC=clang meson setup build -Dfuzzer=enabled -Db_sanitize=address,undefined -Db_lundef=false
# then fuzz with
#   build/test/fuzz/fuzz_decode -max_len=4096 <new corpus dir> test/fuzz/corpus
# `meson test` replays the seed corpus once (-runs=0), so every known input stays a
# regression test.
fuzz_decode = executable('fuzz_decode',
  'fuzz_decode.c',
  dependencies: amoeba_dep,
  c_args: ['-fsanitize=fuzzer-no-link'],
  link_args: ['-fsanitize=fuzzer'],
  override_options: ['b_coverage=false'],
)

test('fuzz corpus',
  fuzz_decode,
  args: ['-runs=0', meson.current_source_dir() / 'corpus'],
  suite: 'fuzz',
)
