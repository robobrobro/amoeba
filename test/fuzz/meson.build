# The harness for amoeba_decode (fuzz_decode.c) runs two ways.
#
# fuzz_replay replays the seed corpus and a fixed set of mutations of it. It needs no
# special compiler, so it runs everywhere `meson test` does, including under an
# emulator.
fuzz_replay = executable('fuzz_replay',
  ['fuzz_decode.c', 'replay.c'],
  dependencies: amoeba_dep,
  override_options: ['b_coverage=false'],
  link_args: get_option('b_coverage') ? ['--coverage'] : [],
)

test('fuzz replay',
  fuzz_replay,
  args: [meson.current_source_dir() / 'corpus', '20000'],
  suite: 'fuzz',
)

# fuzz_decode is the libFuzzer build, for finding new inputs. It needs clang: build with
#   CC=clang meson setup build -Dfuzzer=enabled -Db_sanitize=address,undefined -Db_lundef=false
# then fuzz with
#   build/test/fuzz/fuzz_decode -max_len=4096 <new corpus dir> test/fuzz/corpus
# `meson test` replays the seed corpus once (-runs=0), so every known input stays a
# regression test.
if fuzzer.enabled()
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
endif
