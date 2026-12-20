# Only the library is measured for code coverage (see test/unit/meson.build)
bench_amoeba = executable('bench_amoeba',
  'bench.c',
  dependencies: amoeba_dep,
  override_options: ['b_coverage=false'],
  link_args: get_option('b_coverage') ? ['--coverage'] : [],
)

# Not part of `meson test`; run with `meson test --benchmark` (release build recommended)
benchmark('amoeba', bench_amoeba, timeout: 300)
