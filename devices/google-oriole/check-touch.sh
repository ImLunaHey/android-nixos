#!/bin/sh
set -eu
src=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CC:-cc}" -Wall -Wextra -Werror "$src/check-touch.c" $(pkg-config --cflags --libs libdrm) -o "$work/check"
"$work/check"
if [ "$#" -eq 1 ]; then
    ts=spi@10D40000/touchscreen@0
    mkdir -p "$work/$ts" "$work/tbn"
    for path in tbn/compatible spi@10D40000/compatible "$ts/compatible" "$ts/status" \
        "$ts/st,firmware_names" "$ts/st,max-coords"; do
        fdtget -t bu "$1" "/${path%/*}" "${path##*/}" | python3 -c 'import sys; sys.stdout.buffer.write(bytes(map(int,sys.stdin.read().split())))' > "$work/$path"
    done
    "$work/check" "$work"
    for prop in force-pi-cfg-ver-map disable-auto-fw-update extinfo_override_table; do
        touch "$work/$ts/st,$prop"
        if "$work/check" "$work"; then exit 1; else test "$?" -eq 1; fi
        rm "$work/$ts/st,$prop"
    done
    printf 'st,wrong\000' > "$work/$ts/compatible"
    if "$work/check" "$work"; then exit 1; else test "$?" -eq 1; fi
    echo 'Matched touchscreen, rejected initialization overrides and wrong controller'
fi
