#!/bin/sh
set -eu
cd "$(dirname "$0")"
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT HUP INT TERM
cc -std=c99 -Wall -Wextra -Werror -O1 -I../tests/shims test_boot.c -o "$bin"
"$bin"
