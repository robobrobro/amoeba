default_mode = 'debug'
supported_modes = (default_mode, 'release')
supported_modes_strs = []
default_target = 'x86_64-linux-gnu'
supported_targets = (default_target, 'x86_64-w64-mingw32')
supported_targets_strs = []

for mode in supported_modes:
    if mode != default_mode:
        supported_modes_strs.append(mode)
    else:
        supported_modes_strs.append(f'{mode} (default)')

for target in supported_targets:
    if target != default_target:
        supported_targets_strs.append(target)
    else:
        supported_targets_strs.append(f'{target} (default)')

AddOption('--mode', choices=supported_modes, default=default_mode, action='store', help=f'build mode: {", ".join(supported_modes_strs)}')
AddOption('--target', choices=supported_targets, default=default_target, action='store', help=f'build target: {", ".join(supported_targets_strs)}')

mode = GetOption('mode')
target = GetOption('target')
env = Environment(tools=['default', 'env_base'])

if mode == 'debug':
    env.Tool('env_mode_debug')
else:
    env.Tool('env_mode_release')

if target == 'x86_64-w64-mingw32':
    env.Tool('env_target_windows')

env['BUILD_DIR_SRC'] = env.subst('$BUILD_DIR/src')
lib = SConscript(dirs='src', variant_dir=env.subst('$BUILD_DIR_SRC'), duplicate=False, exports={'env': env})
env.Install('$INSTALL_DIR', lib)

if target == default_target:
    SConscript(dirs='test/unit', variant_dir=env.subst('$BUILD_DIR/test/unit'), duplicate=False, exports={'env': env})
