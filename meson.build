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

subdir('src')

# Unit tests only run on the native (linux) target
if not meson.is_cross_build()
  subdir('test/unit')
  subdir('bench')
  subdir('python')
endif

subdir('doc')
