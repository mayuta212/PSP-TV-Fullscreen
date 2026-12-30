#!/bin/sh
set -eu
cd "$(dirname "$0")"
f=$(mktemp)
trap 'rm -f "$f"' EXIT
cc -std=c11 -Wall -Wextra -Werror -O1 test.c -o "$f"
"$f"
