#!/bin/sh
# Extra args go to the compiler, e.g. ./test/run.sh -DKJ_BASE_DELAY_US=200000
set -e
cd "$(dirname "$0")"
out=$(mktemp); trap 'rm -f "$out"' EXIT
${CC:-gcc} -std=gnu11 -O2 -Wall -Wextra "$@" test_sched.c ../src/sched.c -o "$out" -lm
"$out"
