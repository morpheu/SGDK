#!/bin/sh
# One clean build of SGDK and of every fixture. Runs inside the toolchain image.
#
#   build-fixtures.sh <input-dir> <work-dir> <output-dir> <name=define>...
set -eu

input=$1
work=$2
output=$3
shift 3

# Hand the outputs back to the owner of the mounted directory (matters on Linux).
trap 'chown -R "$(stat -c %u:%g "$output")" "$output"' EXIT

# The SDK is always built at the same path: release LTO bytecode and debug
# information record it. The fixtures are built in the work directory.
"$input"/tests/docker/build-sdk.sh "$input" /sgdk

for fixture in "$@"; do
    name=${fixture%%=*}
    define=${fixture#*=}
    project="$work/fixtures/$name"
    mkdir -p "$project/src"
    cp "$input"/tests/fixtures/src/*.c "$project/src/"
    cd "$project"
    # --build-id=none: the Linux binutils note would land at address 0, on top
    # of the 68000 vector table.
    make -f "/sgdk/makefile.gen" PREFIX=m68k-linux-gnu- \
        EXTRA_FLAGS="-fno-store-merging ${define:+-D$define}" \
        LIBGCC="/sgdk/lib/libgcc.a -Wl,--build-id=none" release
    mkdir -p "$output/$name"
    cp out/release/rom.bin out/release/rom.out out/release/symbol.txt "$output/$name/"
done

mkdir -p "$output/lib"
cp /sgdk/lib/libmd.a /sgdk/lib/libmd_debug.a "$output/lib/"
