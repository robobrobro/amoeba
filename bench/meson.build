bench_amoeba = executable('bench_amoeba',
  'bench.c',
  dependencies: amoeba_dep,
)

# Not part of `meson test`; run with `meson test --benchmark` (release build recommended)
benchmark('amoeba', bench_amoeba, timeout: 300)
