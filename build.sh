#!/bin/bash
# Compile on this machine.  No dependencies beyond a C compiler.
set -e
cd "$(dirname "$0")"
CC=${CC:-cc}; command -v "$CC" >/dev/null || CC=gcc
# -march=native is a big win but not every compiler/arch accepts it.
if echo 'int main(void){return 0;}' | $CC -O3 -march=native -o /dev/null -x c - 2>/dev/null; then
  ARCH="-march=native"
else
  ARCH=""; echo "(這個編譯器不吃 -march=native，改用純 -O3)"
fi
for src in rsearch cubes; do
  [ -f $src.c ] || continue
  $CC -O3 $ARCH -o $src $src.c -lm && echo "編譯好 ./$src"
done
echo
echo "完成。接著可以跑：  ./campaign/run.sh 3h"
