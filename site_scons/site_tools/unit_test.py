from SCons.Errors import StopError
from subprocess import CalledProcessError, PIPE, Popen

def generate(env):
    def valgrind(target, source, env):
        cmd = f'valgrind --error-exitcode=1 --exit-on-first-error=yes --leak-check=full --show-leak-kinds=all --track-origins=yes {source[0].abspath} 2>&1'
        valgrind_proc = Popen(cmd, shell=True, stdout=PIPE)
        tee_proc = Popen(['tee', f'{target[0].abspath}'], stdin=valgrind_proc.stdout)
        valgrind_rc = valgrind_proc.wait()
        tee_rc = tee_proc.wait()

        if valgrind_rc != 0 or tee_rc != 0:
            raise StopError

    def build_and_run_unit_tests(env, name, source, gcda_dir, title='Code Coverage'):
        prog = env.Program(name, source)
        log = env.Command(f'{name}.log', prog, valgrind)
        gcda_dir = str(env.Dir(gcda_dir))
        cov_info = env.Command(f'{name}.info', log, f'lcov -c -d {gcda_dir} --gcov-tool llvm-cov -o $TARGET')
        cov_html = env.Command('coverage-report', cov_info, f'genhtml --branch-coverage --function-coverage --legend -t "{title}" -o $TARGET $SOURCE')
        env.Clean(prog, cov_html)
        return (prog, log, cov_html)

    env.AddMethod(build_and_run_unit_tests, 'UnitTest')

def exists(env):
    return True
