#!/bin/sh
# Native test of the effect maths (Linux, gcc).
set -eu
cd "$(dirname "$0")/.."
gcc -O2 -Wall -Wextra -o /tmp/dc_test tests/test_core.c src/dc_core.c -lm
/tmp/dc_test
# the same maths built for 32-bit x87 like the plugin (needs clang)
clang --target=i686-linux-gnu -O2 -std=c11 -ffreestanding -fno-builtin -nostdlib -static -mno-sse \
  -fno-stack-protector -fno-pic -o /tmp/dc_i686 tests/test_i686.c src/dc_core.c
/tmp/dc_i686
