#!/bin/sh
set -eu
cd "$(dirname "$0")"
f=$(mktemp)
trap 'rm -f "$f"' EXIT HUP INT TERM
cc -std=c99 -Wall -Wextra -Werror -O2 test.c -o "$f"
"$f"
