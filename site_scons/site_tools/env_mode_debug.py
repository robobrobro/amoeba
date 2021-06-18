import os

def generate(env):
    env.AppendUnique(
        CFLAGS = [
            '--coverage',
        ],
        LINKFLAGS = [
            '--coverage',
        ],
    )

def exists(env):
    return True
