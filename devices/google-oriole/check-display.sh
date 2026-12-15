#!/bin/sh
# Linux with a C compiler and libdrm. Optionally pass the merged Oriole DTB.
set -eu
src=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CC:-cc}" -Wall -Wextra -Werror "$src/check-display.c" $(pkg-config --cflags --libs libdrm) -o "$work/check"
"$work/check"
if [ "$#" -eq 1 ]; then
    for path in /compatible /pixel-reboot/compatible /system-controller@17460000/compatible \
        /google_bms/google,bee-name /drmdecon@1C300000/compatible /drmdsim@1C2C0000/compatible \
        /drmdsim@1C2C0000/panel@0/compatible /drmdsim@1C2C0000/panel@0/label \
        /system_dma_heap/dma-heap,name; do
        node=${path%/*}
        mkdir -p "$work$node"
        fdtget -t bu "$1" "${node:-/}" "${path##*/}" | python3 -c 'import sys; sys.stdout.buffer.write(bytes(map(int,sys.stdin.read().split())))' > "$work$path"
    done
    "$work/check" "$work"
    printf 'samsung,s6e3hc3\000' > "$work/drmdsim@1C2C0000/panel@0/compatible"
    if "$work/check" "$work"; then exit 1; else test "$?" -eq 1; fi
    echo 'Merged board passed and mismatched panel rejected'
fi
