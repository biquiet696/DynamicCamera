#!/bin/sh
# Builds DynamicCamera.asi on Linux with LLVM (clang, lld-link, llvm-dlltool, llvm-rc).
# No Windows SDK, no MSVC and no C runtime are needed.
# "./build.sh dev" builds the development version, which writes DynamicCamera.log.   Ubuntu/Debian: sudo apt install clang lld llvm
set -eu
cd "$(dirname "$0")"
CC=${CC:-clang}
DEV=""
[ "${1:-}" = dev ] && DEV="-DDC_DEV"
OUT=build
mkdir -p "$OUT"
CFLAGS="--target=i686-pc-windows-msvc -O2 -std=c11 -ffreestanding -fno-builtin -nostdinc
 -isystem $($CC -print-resource-dir)/include -fno-stack-protector -fno-ident -mno-sse
 -ffile-prefix-map=$(pwd)=. -Wall -Wextra -Wno-unused-parameter $DEV"
for lib in kernel32 user32; do llvm-dlltool -m i386 -k -d tools/def/$lib.def -l "$OUT/$lib.lib"; done
for f in dyncam dc_core crt; do $CC $CFLAGS -c src/$f.c -o "$OUT/$f.obj"; done
llvm-rc -no-preprocess -I src -fo "$OUT/version.res" src/version.rc 2>/dev/null \
  || llvm-rc -I src -fo "$OUT/version.res" src/version.rc
lld-link /nologo /dll /entry:DllMain@12 /nodefaultlib /subsystem:windows,5.01 /machine:x86 \
  /safeseh /dynamicbase /nxcompat /opt:ref /opt:icf /brepro \
  /out:"$OUT/DynamicCamera.asi" "$OUT/dyncam.obj" "$OUT/dc_core.obj" "$OUT/crt.obj" "$OUT/version.res" \
  "$OUT/kernel32.lib" "$OUT/user32.lib"
sha256sum "$OUT/DynamicCamera.asi"
