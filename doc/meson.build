sphinx = find_program('sphinx-build', required: get_option('docs'))
doxygen = find_program('doxygen', required: get_option('docs'))

if sphinx.found() and doxygen.found()
  # breathe runs doxygen itself (see conf.py), so it only needs to be on PATH
  docs = custom_target('docs',
    input: files('conf.py', 'index.rst', '_templates/page.html',
                 '_templates/sidebar/brand.html', '../include/amoeba.h'),
    output: 'html',
    command: [sphinx, '-b', 'html', '-q', '-W', '-c', meson.current_source_dir(),
              meson.current_source_dir(), '@OUTPUT@'],
    # autodoc imports the Python binding, which loads the shared library
    env: {
      'AMOEBA_LIBRARY': amoeba_shared_lib.full_path(),
      'AMOEBA_VERSION': meson.project_version(),
    },
    depends: amoeba_shared_lib,
    build_by_default: false,
    # the version comes from git, which Meson doesn't track as an input
    build_always_stale: true,
    console: true,
  )
  alias_target('docs', docs)
endif
