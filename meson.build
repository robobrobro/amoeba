project('amoeba', 'c',
  version: '0.0.0',
  meson_version: '>=1.1',
  default_options: [
    'c_std=gnu11',
    'warning_level=2',
    'buildtype=debug',
    'b_ndebug=if-release',
  ],
)

amoeba_inc = include_directories('include')

# The fuzzer needs the library instrumented for coverage guidance too
fuzzer = get_option('fuzzer')
if fuzzer.enabled()
  # libFuzzer provides main(), so check with a harness rather than an empty program
  assert(meson.get_compiler('c').links(
           'int LLVMFuzzerTestOneInput(const unsigned char *d, unsigned long n) { return 0; }',
           args: '-fsanitize=fuzzer', name: 'libFuzzer'),
         'the fuzzer option needs a compiler with libFuzzer, such as clang')
  add_project_arguments('-fsanitize=fuzzer-no-link', language: 'c')
endif

subdir('src')

# The tests build for a cross target too if its binaries can run here, which a cross file
# arranges with an exe_wrapper such as QEMU's user-mode emulator
if meson.can_run_host_binaries()
  subdir('test/unit')
  subdir('test/fuzz')
endif

# The benchmark and the Python binding are native only
if not meson.is_cross_build()
  subdir('bench')
  subdir('python')
endif

subdir('doc')
