#!/bin/bash

RUNNER="$1"
LOG="$2"

function usage() {
    echo "usage: ${BASH_SOURCE[0]} runner logfile"
    exit 0
}

[ -z "$RUNNER" ] && usage
[ ! -x "$RUNNER" ] && {
    echo "$RUNNER: not executable"
    exit 1
}

[ -z "$LOG" ] && usage
[ -d "$LOG" ] && {
    echo "$LOG: must not be a directory"
    exit 1
}

"$RUNNER" 2>&1 | tee "$LOG"
output=$(grep '^Assertion failed' "$LOG")

[ ! -z "$output" ] && {
    rm -f "$LOG"
    exit 1
}

exit 0
