# Both a static library (used by the unit tests and benchmarks) and a shared
# library (used by the Python binding)
amoeba_libs = both_libraries('amoeba',
  files('amoeba.c', 'crc32.c'),
  include_directories: [amoeba_inc, include_directories('.')],
  install: true,
)
amoeba_lib = amoeba_libs.get_static_lib()
amoeba_shared_lib = amoeba_libs.get_shared_lib()

install_headers('../include/amoeba.h')

amoeba_dep = declare_dependency(
  link_with: amoeba_lib,
  include_directories: [amoeba_inc, include_directories('.')],
)
