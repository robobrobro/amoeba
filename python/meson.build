# Tests for the Python binding. They load the shared library built from src/.
py = find_program('python3', required: false)

if py.found()
  test('python binding',
    py,
    args: ['-m', 'unittest', 'discover', '-v', '-s', meson.current_source_dir() / 'tests'],
    env: {
      'AMOEBA_LIBRARY': amoeba_shared_lib.full_path(),
      'PYTHONPATH': meson.current_source_dir(),
    },
    depends: amoeba_shared_lib,
  )
endif
