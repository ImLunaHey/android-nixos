#!/bin/sh
# Offline Linux lab. Only a private working directory and synthetic NVMe.
set -eu
umask 077
test "$#" = 1 || { test "$#" = 2 && { test "$2" = --switch || test "$2" = --shell; }; }
switch=0
cd "$1"
if [ "${2:-}" = --switch ]; then switch=1; fi
base=$(sha256sum candidate/boot.img | cut -c1-64)
if [ "${2:-}" = --shell ]; then
    base=$(sha256sum original/boot.img | cut -c1-64)
    test "$base" != "$(sha256sum candidate/boot.img | cut -c1-64)"
fi
(cd candidate && sha256sum -c SHA256SUMS)
(cd oriole-state && sha256sum -c SHA256SUMS)
echo 'e9821847a31efe8268038951cdae69e9593b91fc8f264eef1eb5d3eb5958300f  vendor' | sha256sum -c -
echo '02deebb82bda93be7eaaa4e85cf02c58f858a33a05ab4d19367bb1c0a4714559  Image' | sha256sum -c -
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
echo "$d" > lab-path
cp Image "$d/Image"
if [ "$switch" = 1 ]; then
    # The fixture includes a disposable VM-only signer. Keep this
    # augmented stream out of boot.img and out of all real device builds.
    test -s switch.cpio
    lz4 -dc candidate/initrd.lz4 > "$d/test.cpio"
    cat switch.cpio >> "$d/test.cpio"
    lz4 -l -c "$d/test.cpio" > "$d/test.lz4"
    cat vendor "$d/test.lz4" > "$d/initrd"
else
    cat vendor candidate/initrd.lz4 > "$d/initrd"
fi
cp candidate/boot.img "$d/boot.img"
simg2img oriole-state/userdata.sparse "$d/disk"
cd "$d"
e2fsck -fn disk
test "$(debugfs -R 'cat /.boot-sha256' disk 2>/dev/null)" = "$base"
debugfs -w -R 'write boot.img /.slot-boot' disk
boot() {
    echo "Testing $1"
    timeout 650 qemu-system-aarch64 -machine virt,accel=tcg -cpu max -smp 3 -m 4096 \
      -nodefaults -display none -serial stdio -no-reboot -nic none \
      -drive file=disk,format=raw,if=none,id=testdisk,cache=writeback \
      -device nvme,drive=testdisk,serial=ORIOLE-STATE-LAB-001 -kernel Image -initrd initrd \
      -append "console=ttyAMA0 earlycon=pl011,0x9000000 loglevel=8 panic=1 rdinit=/oriole-entry printk.devkmsg=on oriole.lab=$1 systemd.log_target=kmsg systemd.journald.forward_to_console=1" \
      > "$1.log" 2>&1 || { tail -25 "$1.log"; exit 1; }
    cp "$1.log" "$OLDPWD/$1.log"
    grep -q 'Run /oriole-entry as init process' "$1.log"
    if grep -Eq 'Kernel panic|Decoding failed|Failed to execute /oriole-entry' "$1.log"; then exit 1; fi
}
for op in saved restored; do
    boot "$op"
    grep "Oriole state lab $op drawing and ink" "$op.log"
    grep "Oriole $op Nix profile and home" "$op.log"
    grep 'Slot lab matched full boot image' "$op.log"
    grep 'Oriole stage 2 Nix daemon and store verified' "$op.log"
    grep 'Reached target Multi-User System' "$op.log"
    grep 'Oriole volume synced and read-only' "$op.log"
    grep 'reboot: Restarting system' "$op.log"
    if grep -Eq 'Failed to start|live .*timed out|EXT4-fs error|live startup timeout' "$op.log"; then exit 1; fi
    e2fsck -fn disk
done
grep 'Slot lab changed only A success bit' saved.log
grep 'Slot lab persisted success, no rewrite' restored.log
if [ "$switch" = 1 ]; then
    grep 'Oriole lab rejected SSH login key as signer' saved.log
    grep 'Oriole lab switched over SSH' saved.log
    grep 'Oriole lab switched generation survived reboot' restored.log
    grep 'Oriole lab rolled back over SSH' restored.log
    cat "$OLDPWD/vendor" "$OLDPWD/candidate/initrd.lz4" > initrd
fi
grep -q 'system.tar.xz: OK' saved.log
if grep -q 'system.tar.xz: OK' restored.log; then exit 1; fi
tune2fs -U random disk
boot wrong
grep -q 'sb\[56\]' wrong.log
if grep -Eq 'EXT4-fs \(nvme0n1\)|launching NixOS stage 2' wrong.log; then exit 1; fi
echo 'Rejected wrong volume before mounting'
boot recovery
grep 'init first stage started' recovery.log
if grep -q 'oriole ui:' recovery.log; then exit 1; fi
echo 'Vendor recovery route selected in the emulator'
