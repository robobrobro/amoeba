from SCons.Action import Action
from SCons.Builder import Builder
from subprocess import run

def generate(env):
    def build_and_run_unit_tests(env, name, source, gcda_dir, title='Code Coverage'):
        prog = env.Program(name, source)
        log = env.Command(f'{name}.log', prog, f'$SOURCE | tee $TARGET')
        gcda_dir = str(env.Dir(gcda_dir))
        cov_info = env.Command(f'{name}.info', log, f'lcov -c -d {gcda_dir} --gcov-tool llvm-cov -o $TARGET')
        cov_html = env.Command('coverage-report', cov_info, f'genhtml --branch-coverage --function-coverage --legend -t "{title}" -o $TARGET $SOURCE')
        env.Clean(prog, cov_html)
        return (prog, log, cov_html)

    env.AddMethod(build_and_run_unit_tests, 'UnitTest')

def exists(env):
    return True
