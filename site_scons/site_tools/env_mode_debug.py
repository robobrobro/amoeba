import os

def generate(env):
    env.AppendUnique(
        CFLAGS = [
            '-g',
            '--coverage',
        ],
        LINKFLAGS = [
            '--coverage',
        ],
    )

def exists(env):
    return True
