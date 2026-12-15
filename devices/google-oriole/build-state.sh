#!/bin/sh
# ARM64 Linux, offline. A private temporary regular file is the only target.
# Refuse an output path, block device or size argument.
set -eu
umask 077
test "$#" = 0 || { test "$#" = 2 && { test "$1" = --bind-boot || test "$1" = --permanent; }; } || exit 2
permanent=0
density=262144
journal=32
test ! -e ./oriole-state && test ! -L ./oriole-state
d=$(mktemp -d ./state-work.XXXXXXXX)
trap 'rm -rf "$d"' EXIT
mkdir -m 700 "$d/source" "$d/source/files" "$d/source/settings" "$d/result"
printf '%s\n' 'oriole-state-v1' > "$d/source/.layout"
if [ "$#" = 2 ]; then
    printf '%s\n' "$2" | grep -Eq '^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$'
    test "${#2}" = 36
    test -f candidate/boot.img && test ! -L candidate/boot.img
    test "$(stat -c %s candidate/boot.img)" = 67108864
    (cd candidate && sha256sum -c SHA256SUMS)
    sha256sum candidate/boot.img > "$d/hash"
    cut -c1-64 "$d/hash" > "$d/source/.boot-sha256"
    chmod 400 "$d/source/.boot-sha256"
    if [ "$1" = --permanent ]; then
        permanent=1
        density=1048576
        journal=16
        test -f system.tar.xz && test ! -L system.tar.xz
        xz -t system.tar.xz
        cp system.tar.xz "$d/source/system.tar.xz"
        chmod 400 "$d/source/system.tar.xz"
        mkdir -m 700 "$d/source/home"
        chown 1000:1000 "$d/source/home"
    fi
    set -- -U "$2"
    # Fixed physical extent. Omit online-growth reservations so the
    # compressed system still fits a single verified Fastboot transfer.
    if [ "$permanent" = 1 ]; then set -- "$@" -O ^resize_inode; fi
fi
size=118398996480
truncate -s "$size" "$d/userdata.raw"
test -f "$d/userdata.raw" && test ! -L "$d/userdata.raw"
# Initialize all inode tables and journal blocks. Skipped sectors on an
# existing device need not be zero. Avoid relying on a pre-zeroed volume.
mkfs.ext4 "$@" -q -b 4096 -L ORIOLE_STATE -m 1 -i "$density" -J size="$journal" \
    -E lazy_itable_init=0,lazy_journal_init=0,nodiscard \
    -d "$d/source" "$d/userdata.raw"
e2fsck -fn "$d/userdata.raw"
# Include every allocated block, including all-zero journal and inode blocks.
ext2simg "$d/userdata.raw" "$d/result/userdata.sparse"
test "$(stat -c %s "$d/result/userdata.sparse")" -le 261095424
simg2img "$d/result/userdata.sparse" "$d/roundtrip.raw"
test "$(stat -c %s "$d/roundtrip.raw")" = "$size"
e2fsck -fn "$d/roundtrip.raw"
test "$(debugfs -R 'cat /.layout' "$d/roundtrip.raw")" = oriole-state-v1
if [ "$#" -ge 2 ]; then
    debugfs -R 'cat /.boot-sha256' "$d/roundtrip.raw" > "$d/proof"
    cmp "$d/proof" "$d/source/.boot-sha256"
fi
if [ "$permanent" = 1 ]; then
    debugfs -R "stat /home" "$d/roundtrip.raw" | grep -E 'User: +1000 +Group: +1000'
    debugfs -R "dump /system.tar.xz $d/seed" "$d/roundtrip.raw"
    cmp system.tar.xz "$d/seed"
fi
for dir in settings files; do
    debugfs -R "stat /$dir" "$d/roundtrip.raw" | grep 'Type: directory'
done
dumpe2fs -h "$d/roundtrip.raw" > "$d/result/filesystem.txt"
grep -E 'UUID|volume name|Block count|Block size|Inode count' "$d/result/filesystem.txt"
(cd "$d/result"; sha256sum userdata.sparse filesystem.txt > SHA256SUMS)
mv -T "$d/result" ./oriole-state
