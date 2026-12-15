# Pixel 6 temporary boot diagnostic

This test checks whether Linux can start a Nix-built process instead of
Android init. It uses the same Linux kernel as the restored phone. The
upstream USB probe and full NixOS lab remain separate experiments.

## Host test on 2026-12-12

The verified `CP1A.260305.018` factory image contains a v4 `boot.img` with
a 16,577,818-byte legacy LZ4 kernel and no generic ramdisk. Its v4
`vendor_boot.img` contains the platform and module ramdisks, including the
stock `init`. The test adds a generic ramdisk containing one regular executable
at `/init`. Android's [vendor boot format](https://source.android.com/docs/core/architecture/partitions/vendor-boot-partitions)
places the generic ramdisk last. The test relies on that order.

The [program](handoff.c) writes a fixed marker to standard output as PID 1,
waits 12 seconds and requests a normal restart. It loads no modules, opens no
devices and mounts no filesystems. There is no shell, USB console or charging
service. Kernel and firmware behavior on hardware still need observation.
If the bootloader ignores the generic ramdisk, the stock startup path may run.

From the repository on ARM64 Linux, build the generic ramdisk with
`nix build .#oriole-handoff -o result-handoff`. Work in a private directory
outside the repository for the rest. Use only the verified matching
[stock kit](stock-recovery.md). Keep the original archives intact.

1. From the nested image ZIP, read the kernel payload of `boot.img` starting
   at offset 4096 for the kernel length above. Save as `kernel.lz4`. Its SHA-256
   is `8c941d4cd5f529746ce013e4ff9dbb21fd3f12f0c260848fcaa2ce30068c6562`.
2. Copy `result-handoff/initrd.lz4` into the private directory. Use Android
   tools to package and unpack it. Check both unpacked payloads byte for byte.
3. For QEMU only, concatenate the vendor ramdisk section of this exact
   `vendor_boot.img` (offset 4096, length 31,172,104 bytes, no trailing page
   padding) with `initrd.lz4` to form `test-initrd`. Never include that combined
   file in the candidate image.

```sh
mkbootimg --header_version 4 --kernel kernel.lz4 --ramdisk initrd.lz4 \
  --cmdline rdinit=/init --output candidate.img
unpack_bootimg --boot_img candidate.img --out unpacked
cmp kernel.lz4 unpacked/kernel && cmp initrd.lz4 unpacked/ramdisk
lz4 -dc kernel.lz4 > Image
timeout 45 qemu-system-aarch64 -machine virt,accel=tcg -cpu max -m 1024 \
  -nodefaults -display none -serial stdio -no-reboot -nic none \
  -kernel Image -initrd test-initrd \
  -append 'console=ttyAMA0 earlycon=pl011,0x9000000 loglevel=6 panic=1 rdinit=/init'
```

The 16,592,896-byte unsigned candidate had SHA-256
`4182a9b9f0877a2211f8425fcb77b9ba0d7ca34f383dc87c784f44debc64a015`.
QEMU printed `oriole handoff reached PID 1` and `Restarting system` at
about 13 seconds, exiting successfully. QEMU supplies its own device tree
and does not test Pixel Fastboot, verified boot, hardware reset or charging.
A black screen or timed reboot alone cannot prove the marker was reached.

Follow the [recovery requirements](../../docs/recovery.md). A locked device
requires a separately authorized [unlock and factory reset](https://source.android.com/docs/core/architecture/bootloader/locking_unlocking).
Stop on any rejection. Do not flash the candidate, change slots, modify
verification settings or relock to troubleshoot it.

## Pixel result on 2026-12-12

The [inspected Pixel](inspection.md) was unlocked with the owner's permission.
After checking its identity, firmware, slot state, battery, image header,
payload hashes, total size and digest, the host issued a single Fastboot
`boot` request. Both upload and boot returned `OKAY`. Bootloader Fastboot
was reachable again and reported `enter-reason` as `reboot bootloader`.
The last observed USB disconnect before this check lasted about 1.9 seconds.
That interval is too short to demonstrate the programmed wait. There was no
hardware console marker. Treat execution on the phone as unconfirmed.
The owner confirmed Android setup appeared after a normal Fastboot reboot.

Before another attempt, capture timestamped USB transitions from the start
of the request and arrange a distinct observable signal from PID 1. Avoid
inferring execution from Fastboot acceptance alone.
