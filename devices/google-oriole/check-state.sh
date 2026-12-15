#!/bin/sh
# No disk argument. The only disk is a new regular file under mktemp.
set -eu
umask 077
test "$#" = 3 || { echo "usage: sh check-state.sh Image vendor-ramdisk state-lab-initrd" >&2; exit 2; }
verify() {
    test "$(sha256sum "$1" | cut -d' ' -f1)" = "$2"
}
verify "$1" 02deebb82bda93be7eaaa4e85cf02c58f858a33a05ab4d19367bb1c0a4714559
verify "$2" e9821847a31efe8268038951cdae69e9593b91fc8f264eef1eb5d3eb5958300f
grep -aq 'Oriole state lab' "$3"
src=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cp "$1" "$d/Image"
cp "$2" "$d/initrd"
lz4 -l -c < "$3" >> "$d/initrd"
cd "$d"
sh "$src/build-state.sh"
simg2img oriole-state/userdata.sparse volume
# Change only the private lab copy to the synthetic test UUID.
tune2fs -U 5291aa71-d6e8-4a82-b364-1ffd2efe9117 volume
boot() {
    timeout 45 qemu-system-aarch64 -machine virt,accel=tcg -cpu max -smp 2 -m 1536 \
      -nodefaults -display none -serial stdio -no-reboot -nic none \
      -drive file=volume,format=raw,if=none,id=testdisk,cache=directsync \
      -device nvme,drive=testdisk,serial=ORIOLE-STATE-LAB-001 \
      -kernel Image -initrd initrd \
      -append 'console=ttyAMA0 earlycon=pl011,0x9000000 loglevel=7 panic=1 rdinit=/init printk.devkmsg=on' \
      > console 2>&1 || { tail -28 console; exit 1; }
    grep -E 'oriole ui:|nvme|Kernel panic|EXT4-fs|Restarting system' console
    grep -q 'NixOS stage 1 service running' console
    grep -q 'reboot: Restarting system' console
    if grep -Eq 'Kernel panic|fallback timer fired|init first stage|Decoding failed' console; then exit 1; fi
}
for op in saved restored; do
    boot
    grep -q "Oriole state lab $op drawing and ink" console
    grep -q "Oriole state lab clean unmount" console
    e2fsck -fn volume
done
# A corrupt committed file must never be accepted or replaced silently.
printf 'bad' > bad
debugfs -w -R 'rm /settings/sketch.v1' volume
debugfs -w -R 'write bad /settings/sketch.v1' volume
boot
grep -q 'result!=LOAD_INVALID' console
if grep -q 'Oriole state lab .*drawing' console; then exit 1; fi
debugfs -R 'dump /settings/sketch.v1 after' volume
test "$(sha256sum < bad)" = "$(sha256sum < after)"
# A nonmatching UUID must stop the service before mounting the disk.
tune2fs -U random volume
fingerprint() {
    img2simg -s volume check.sparse 4096
    sha256sum check.sparse
}
before=$(fingerprint)
boot
grep -q 'oriole ui: lab_medium()' console
if grep -q 'EXT4-fs (nvme0n1)' console; then exit 1; fi
test "$before" = "$(fingerprint)"
echo "Persistence, torn save, invalid file and wrong volume passed"
