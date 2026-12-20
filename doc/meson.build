sphinx = find_program('sphinx-build', required: get_option('docs'))
doxygen = find_program('doxygen', required: get_option('docs'))

if sphinx.found() and doxygen.found()
  # breathe runs doxygen itself (see conf.py), so it only needs to be on PATH
  docs = custom_target('docs',
    input: files('conf.py', 'index.rst', '_templates/page.html', '../include/amoeba.h'),
    output: 'html',
    command: [sphinx, '-b', 'html', '-q', '-W', '-c', meson.current_source_dir(),
              meson.current_source_dir(), '@OUTPUT@'],
    build_by_default: false,
    console: true,
  )
  alias_target('docs', docs)
endif
