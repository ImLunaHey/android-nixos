#!/bin/sh
# Linux, no physical devices. Use only a disposable copy of the private pair.
set -eu
umask 077
test "$#" = 1 || { echo "usage: sh check-installed.sh private-build-directory" >&2; exit 2; }
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cd "$1"
(cd candidate; sha256sum -c SHA256SUMS)
(cd oriole-state; sha256sum -c SHA256SUMS)
echo 'e9821847a31efe8268038951cdae69e9593b91fc8f264eef1eb5d3eb5958300f  vendor' | sha256sum -c -
cp Image "$d/Image"
cp candidate/boot.img "$d/boot.img"
cat vendor candidate/initrd.lz4 > "$d/initrd"
if test -d initial; then
    (cd initial; sha256sum -c SHA256SUMS)
    cp initial/boot.img "$d/initial.img"
    cat vendor initial/initrd.lz4 > "$d/initial.initrd"
fi
cp oriole-state/userdata.sparse "$d/input"
cd "$d"
echo '02deebb82bda93be7eaaa4e85cf02c58f858a33a05ab4d19367bb1c0a4714559  Image' | sha256sum -c -
simg2img input volume
e2fsck -fn volume
# Only the opt-in pair contains a digest. Supply its actual boot image
# as a regular file on the disposable copy for the guest verifier.
digest=$(debugfs -R 'cat /.boot-sha256' volume 2>/dev/null)
if [ -f initial.img ]; then
    test "$digest" = "$(sha256sum initial.img | cut -c1-64)"
    test "$digest" != "$(sha256sum boot.img | cut -c1-64)"
    debugfs -w -R 'write initial.img /.slot-boot' volume
elif [ -n "$digest" ]; then
    test "$digest" = "$(sha256sum boot.img | cut -c1-64)"
    debugfs -w -R 'write boot.img /.slot-boot' volume
    e2fsck -fn volume
fi
boot() {
    timeout 35 qemu-system-aarch64 -machine virt,accel=tcg -cpu max -smp 2 -m 1536 \
      -nodefaults -display none -serial stdio -no-reboot -nic none \
      -drive file=volume,format=raw,if=none,id=testdisk,cache=directsync \
      -device nvme,drive=testdisk,serial=ORIOLE-STATE-LAB-001 -kernel Image -initrd initrd \
      -append "console=ttyAMA0 earlycon=pl011,0x9000000 loglevel=7 panic=1 rdinit=/oriole-entry printk.devkmsg=on oriole.lab=$1" \
      > console 2>&1 || { tail -22 console; exit 1; }
    grep -q 'Run /oriole-entry as init process' console
    if grep -Eq 'Kernel panic|Decoding failed|Failed to execute /oriole-entry' console; then exit 1; fi
}
if [ -f initial.img ]; then
    mv initrd update.initrd
    mv initial.initrd initrd
    boot saved
    grep 'Oriole state lab saved drawing and ink' console
    grep 'Slot lab matched full boot image' console
    grep 'Oriole state lab clean unmount' console
    mv update.initrd initrd
    # A stale boot partition must fail the new seal before slot simulation.
    boot stale
    grep -q 'Installed network update ready' console
    grep -q 'Drawing and ink restored' console
    grep -q 'close(boot) && matched' console
    grep -q 'Oriole storage cleanly unmounted' console
    grep -q 'installed startup stopped' console
    if grep -q 'Slot lab matched full boot image' console; then exit 1; fi
    echo 'Update rejected stale boot image'
    debugfs -w -R 'rm /.slot-boot' volume
    debugfs -w -R 'rm /.slot-test' volume
    debugfs -w -R 'write boot.img /.slot-boot' volume
fi
for op in saved restored; do
    boot "$op"
    grep -q 'NixOS stage 1 service running' console
    grep -q 'Oriole installed state ready' console
    if [ -f initial.img ]; then
        grep 'Installed network update ready' console
        grep 'Oriole state lab restored drawing and ink' console
        test "$digest" = "$(debugfs -R 'cat /.boot-sha256' volume 2>/dev/null)"
    else
        grep "Oriole state lab $op drawing and ink" console
    fi
    if [ -n "$digest" ]; then grep 'Slot lab matched full boot image' console; fi
    if [ "$op" = saved ]; then
        grep 'Slot lab changed only A success bit' console
    else
        grep 'Slot lab persisted success, no rewrite' console
    fi
    grep -q 'Oriole state lab clean unmount' console
    grep -q 'reboot: Restarting system' console
    e2fsck -fn volume
done
tune2fs -U random volume
fingerprint() {
    img2simg -s volume verify.sparse 4096
    sha256sum verify.sparse
}
before=$(fingerprint)
boot wrong
grep -q 'installed startup stopped' console
if grep -q 'EXT4-fs (nvme0n1)' console; then exit 1; fi
test "$before" = "$(fingerprint)"
echo 'Wrong volume rejected before mount'
boot recovery
grep 'init first stage started' console
if grep -q 'oriole ui:' console; then exit 1; fi
echo 'Stock init reached. Pixel recovery remains untested.'
