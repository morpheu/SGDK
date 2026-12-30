#!/bin/sh
# Builds the benchmark sample, unattended, with the SDK of a source tree.
#
#   build-benchmark.sh <source-dir> <work-dir> <output-dir>
set -eu

src=$1
work=$2
out=$3

"$src/tests/docker/build-sdk.sh" "$src" /sgdk >/dev/null
rm -rf "$work"
mkdir -p "$work" "$out"
cp -R "$src/sample/benchmark/src" "$src/sample/benchmark/inc" "$src/sample/benchmark/res" "$work"
cd "$work"
# --build-id=none: older revisions do not pass it, and the Linux binutils note
# would overlap the 68000 vector table.
make -f /sgdk/makefile.gen PREFIX=m68k-linux-gnu- \
    EXTRA_FLAGS="-fno-store-merging -DBENCHMARK_UNATTENDED" \
    LIBGCC="/sgdk/lib/libgcc.a -Wl,--build-id=none" CONVSYM=true release
cp out/release/rom.bin "$out/"
m68k-linux-gnu-nm -S -n out/release/rom.out >"$out/nm.txt"
