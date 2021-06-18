def generate(env):
    env.AppendUnique(
        LINKFLAGS = [
            '-municode',
        ],
    )

def exists(env):
    return True
