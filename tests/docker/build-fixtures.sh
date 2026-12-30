#!/bin/sh
# One clean build of SGDK and of every fixture. Runs inside the toolchain image.
#
#   build-fixtures.sh <input-dir> <work-dir> <output-dir> <name=define>...
set -eu

input=$1
work=$2
output=$3
shift 3

# The SDK is always built at the same path: release LTO bytecode and debug
# information record it. The fixtures are built in the work directory.
"$input"/tests/docker/build-sdk.sh "$input" /sgdk
# The resource compiler runs xgmtool to convert XGM music.
gcc -O2 -w -I"$input/tools/xgmtool/inc" "$input"/tools/xgmtool/src/*.c -lm -o /sgdk/bin/xgmtool

for fixture in "$@"; do
    name=${fixture%%=*}
    define=${fixture#*=}
    project="$work/fixtures/$name"
    mkdir -p "$project/src"
    cp "$input"/tests/fixtures/src/*.c "$project/src/"
    # The sound fixtures share their source.
    case $name in sound*) cp "$input"/tests/fixtures/sound/src/*.c "$project/src/" ;; esac
    # Sources of one fixture are added, and replace common files of the same name.
    if [ -d "$input/tests/fixtures/$name/src" ]; then
        cp "$input/tests/fixtures/$name/src"/* "$project/src/"
    fi
    # Resources belong to one fixture, so that the others do not change.
    if [ -d "$input/tests/fixtures/$name/res" ]; then
        cp -R "$input/tests/fixtures/$name/res" "$project/"
    fi
    cd "$project"
    # --build-id=none: older revisions do not pass it, and the Linux binutils note
    # would overlap the 68000 vector table. "plainlink" links without it, to check
    # that makefile.gen handles it.
    build_id="-Wl,--build-id=none"
    if [ "$name" = plainlink ]; then build_id=; fi
    # The probe is retained data that no code refers to (see main.c).
    keep=
    if [ "${define%%=*}" = FIXTURE_PROBE ]; then keep="-Wl,--undefined=fixtureProbe"; fi
    # "debug..." fixtures use the debug library. convsym is not built here, so
    # the symbol table is not injected.
    profile=release
    case $name in debug*) profile=debug ;; esac
    make -f "/sgdk/makefile.gen" PREFIX=m68k-linux-gnu- \
        EXTRA_FLAGS="-fno-store-merging ${define:+-D$define}" \
        LIBGCC="/sgdk/lib/libgcc.a $build_id -Wl,-Map=rom.map $keep" CONVSYM=true "$profile"
    # Newer revisions write to out/release, SGDK 2.11 writes to out.
    built=out/$profile
    [ -f "$built/rom.out" ] || built=out
    mkdir -p "$output/$name"
    cp "$built/rom.bin" "$built/rom.out" "$built/symbol.txt" "$output/$name/"
    # Inputs of the size measurement. The release build pads rom.bin in place,
    # so the unpadded image comes from a second objcopy.
    m68k-linux-gnu-objcopy -O binary "$built/rom.out" "$output/$name/unpadded.bin"
    m68k-linux-gnu-objdump -h "$built/rom.out" | sed 1,3d >"$output/$name/sections.txt"
    m68k-linux-gnu-nm -S -n "$built/rom.out" >"$output/$name/nm.txt"
    m68k-linux-gnu-nm -A --defined-only "$built/sega.o" "$built"/src/*.o \
        >"$output/$name/objects.txt"
    # LTO object names in the map are random temporary files.
    sed 's|/tmp/cc[A-Za-z0-9]*\.ltrans|/tmp/lto.ltrans|g' rom.map >"$output/$name/rom.map"
done

mkdir -p "$output/lib"
cp /sgdk/lib/libmd.a /sgdk/lib/libmd_debug.a "$output/lib/"
# Name to source object index used by the size attribution.
{
    m68k-linux-gnu-nm -A --defined-only /sgdk/lib/libmd.a
    cat /sgdk/lib/symbols-static.txt
} >"$output/lib/symbols.txt"
