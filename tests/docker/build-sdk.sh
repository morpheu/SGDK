#!/bin/sh
# Builds SGDK (native tools and both libraries) from a source tree into a new
# directory. Runs inside the toolchain image.
#
#   build-sdk.sh <source-dir> <destination-dir>
set -eu

src=$1
sdk=$2

mkdir -p "$sdk"
cp -R "$src"/. "$sdk"
# The prebuilt libraries were produced on Windows with LTO and must not be mixed
# with another compiler. lib/libgcc.a is kept: it is the 68000 build of libgcc.
rm -f "$sdk"/lib/libmd.a "$sdk"/lib/libmd_debug.a

make -C "$sdk/tools/sjasm/src" >/dev/null
install -m 755 "$sdk/tools/sjasm/src/sjasm" /usr/local/bin/sjasm
gcc -O2 -o /usr/local/bin/bintos "$sdk/tools/bintos/src/bintos.c"

# GCC names LTO sections with a random id. A seed taken from the output file
# makes the libraries reproducible without changing makelib.gen, so that older
# revisions can be built the same way. The seed must differ between files.
# The destination directory is also recorded in the libraries: callers that
# compare outputs must use the same one (/sgdk).
cc=$(mktemp)
cat >"$cc" <<WRAPPER
#!/bin/sh
output=
previous=
for argument; do
    if [ "\$previous" = -o ]; then output=\$argument; fi
    previous=\$argument
done
exec m68k-linux-gnu-gcc -frandom-seed="\$output" "\$@"
WRAPPER
chmod +x "$cc"

cd "$sdk"
# -fno-store-merging: GCC may merge byte writes into a word write at an odd
# address, which is an address error on the 68000.
for type in release debug; do
    make -f makelib.gen PREFIX=m68k-linux-gnu- CC="$cc" \
        EXTRA_FLAGS=-fno-store-merging "$type"
done
# Static functions are not listed for the release library. A second compilation
# at -O0, used only to index names by source file, lists them. Nothing from it is
# linked into a ROM.
index=$(mktemp -d)
find src -name '*.c' ! -path 'src/boot/*' | sort | while read -r source; do
    object=$(basename "$source" .c).o
    # Best effort: older revisions lay out generated headers differently. The
    # names of a file that does not compile are reported as "unknown".
    if m68k-linux-gnu-gcc -m68000 -O0 -DSGDK_GCC -fms-extensions -fno-builtin -w \
        -I. -Isrc -Iinc -Ires -Iout/release -c "$source" -o "$index/$object"; then
        m68k-linux-gnu-nm --defined-only "$index/$object" \
            | sed "s|^|lib/libmd.a:$object:|" >>lib/symbols-static.txt
    else
        echo "warning: $source is not in the symbol index"
    fi
done
rm -rf "$index"
rm -rf "$cc" out tools/sjasm/src/sjasm tools/sjasm/src/*.o
