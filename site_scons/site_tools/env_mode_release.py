def generate(env):
    env.AppendUnique(
        CFLAGS = [
            '-Os',
        ],
        LINKFLAGS = [
            '-s',
        ],
    )

def exists(env):
    return True
