#!/bin/sh
# Host-only fixture test. Pass the compiled check-interface and merged DTB.
set -eu
test "$#" -eq 2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
bus=hsi2c@10D50000
fg=$bus/max77759fg@36
chg=$bus/max77759chrg@69
for p in aliases/i2c12 usb@11110000/compatible phy@11100000/compatible \
    "$bus/compatible" "$fg/compatible" "$fg/status" "$fg/reg" \
    "$fg/maxim,gauge-type" "$fg/maxim,rsense-default" "$chg/compatible" "$chg/status" "$chg/reg"; do
    mkdir -p "$work/${p%/*}"
    fdtget -t bu "$2" "/${p%/*}" "${p##*/}" | python3 -c 'import sys; sys.stdout.buffer.write(bytes(map(int,sys.stdin.read().split())))' > "$work/$p"
done
"$1" --board "$work"
for p in aliases/i2c12 "$fg/maxim,rsense-default" "$fg/compatible" "$chg/reg" usb@11110000/compatible; do
    mv "$work/$p" "$work/good"
    printf 'unknown\000' > "$work/$p"
    if "$1" --board "$work"; then exit 1; else test "$?" -eq 1; fi
    mv "$work/good" "$work/$p"
done
echo 'Power board passed. Rejected wrong bus, sense resistance, gauge, charger address and USB device.'
