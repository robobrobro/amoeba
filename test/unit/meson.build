# Only the library is measured for code coverage, so build the tests without
# coverage instrumentation. They still link against the instrumented library,
# which needs the gcov runtime.
test_amoeba = executable('test_amoeba',
  'test_amoeba.c',
  dependencies: amoeba_dep,
  override_options: ['b_coverage=false'],
  # --wrap lets the tests make realloc fail
  link_args: ['-Wl,--wrap=realloc'] + (get_option('b_coverage') ? ['--coverage'] : []),
)

test('amoeba', test_amoeba, suite: 'unit')
