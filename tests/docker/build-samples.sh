#!/bin/sh
# Compiles every sample with the SDK of a source tree, in release and debug.
#
#   build-samples.sh <source-dir> <work-dir> <output-dir>
#
# Writes results.txt, one "<sample> <profile> <passed|failed>" per line, and one
# log for each build. A failed sample does not stop the others.
set -eu

src=$1
work=$2
out=$3

# Some samples need a module which is off by default and requires the library to
# be rebuilt. They use a second SDK with those modules on.
# MegaWiFi also needs bank switching.
modules="MODULE_SERIAL MODULE_MEGAWIFI MODULE_MEGAWIFI_ASYNC MODULE_LINK_CABLE ENABLE_BANK_SWITCH"
copy=$(mktemp -d)
cp -R "$src"/. "$copy"
for module in $modules; do
    sed -i "s/^\(#define $module  *\)0/\11/" "$copy/inc/config.h"
    grep -q "^#define $module  *1" "$copy/inc/config.h"
done

"$src/tests/docker/build-sdk.sh" "$src" /sgdk >/dev/null
"$src/tests/docker/build-sdk.sh" "$copy" /sgdk-modules >/dev/null
# The resource compiler runs xgmtool to convert XGM music.
for sdk in /sgdk /sgdk-modules; do
    gcc -O2 -w -I"$src/tools/xgmtool/inc" "$src"/tools/xgmtool/src/*.c -lm -o "$sdk/bin/xgmtool"
done
mkdir -p "$out"

find "$src/sample" -type d -name src | sed "s|^$src/sample/||; s|/src\$||" | sort |
while read -r sample; do
    name=$(echo "$sample" | tr / .)
    case $sample in
        serial/*|megawifi/*|linkcable/*) export GDK=/sgdk-modules ;;
        *) export GDK=/sgdk ;;
    esac
    for profile in release debug; do
        rm -rf "$work"
        mkdir -p "$work"
        cp -R "$src/sample/$sample"/. "$work"
        # convsym is not built here, so debug symbols are not injected.
        if make -C "$work" -f "$GDK/makefile.gen" PREFIX=m68k-linux-gnu- \
            EXTRA_FLAGS=-fno-store-merging LIBGCC="$GDK/lib/libgcc.a" CONVSYM=true \
            "$profile" </dev/null >"$out/$name.$profile.log" 2>&1; then
            status=passed
        else
            status=failed
        fi
        echo "$sample $profile $status" >>"$out/results.txt"
    done
done
