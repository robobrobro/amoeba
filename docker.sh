#!/bin/bash

set -e

IMAGE="foehawk/cross-compilers:clang"
DIR="$(realpath "$(dirname "${BASH_SOURCE[0]}")")"

(
cd "$DIR"
docker run --rm -it -v "$PWD:$PWD" -w "$PWD" -u $(id -u):$(id -g) "$IMAGE" "$@"
)
