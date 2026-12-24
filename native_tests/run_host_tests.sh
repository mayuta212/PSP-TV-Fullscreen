#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT HUP INT TERM
cc -O1 -std=c99 -Wall -Wextra -Werror -I native_tests/host_shims native_tests/mock_state_test.c -o "$bin"
"$bin"
