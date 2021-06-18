def generate(env):
    mode = env.GetOption('mode')
    target = env.GetOption('target')
    clang_ver = 12

    env.Replace(
        BUILD_DIR = f'#build/{mode}/{target}',
        INSTALL_DIR = f'#build/bin/{mode}/{target}',
        AS = f'llvm-as-{clang_ver}',
        AR = f'llvm-ar-{clang_ver}',
        CC = f'clang-{clang_ver}',
        COV = f'llvm-cov-{clang_ver}',
        LINK = f'clang-{clang_ver}',
        OC = f'{target}-objcopy',
    )

    env.AppendUnique(
        CFLAGS = [
            '-Wall',
            '-Werror',
            '-Wextra',
            '-target', target,
        ],
        CPPPATH = [
            '#include',
        ],
        LIBPATH = [
            '$INSTALL_DIR',
        ],
        LINKFLAGS = [
            '-target', target,
        ],
    )

def exists(env):
    return True
