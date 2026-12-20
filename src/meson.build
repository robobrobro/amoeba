amoeba_lib = static_library('amoeba',
  files('amoeba.c', 'crc32.c'),
  include_directories: [amoeba_inc, include_directories('.')],
  install: true,
)

install_headers('../include/amoeba.h')

amoeba_dep = declare_dependency(
  link_with: amoeba_lib,
  include_directories: [amoeba_inc, include_directories('.')],
)
