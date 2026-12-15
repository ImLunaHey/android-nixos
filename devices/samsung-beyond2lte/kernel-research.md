# Native kernel research for SM-G975F

Research date: 15 December 2026. **Recommend the Omnipha Exynos 9820 tree
for the first offline NixOS kernel build.** This is a source selection, not
a tested boot image or installation procedure. No kernel was built or booted
during this research; the phone stayed in stock Android. Follow the
[recovery requirements](../../docs/recovery.md) and the limited
[stock restore rehearsal](stock-recovery.md).

Subsequent implementation and build results are recorded separately in the
[offline Samsung build](build.md); the research observations below retain
their original scope.

## Recommended source

- Repository: [omnipha/linux-samsung-s10-exynos9820](https://github.com/omnipha/linux-samsung-s10-exynos9820).
- Inspected commit: `bc353555b73369c408ef60a458525eda30f6bc1a`.
- Its [Makefile](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/Makefile)
  identifies Linux `7.3.8`. This is a mainline-based community fork with
  substantial device changes, not support available merely by choosing a
  stock upstream kernel.
- Starting config: [`arch/arm64/configs/beyond2lte_defconfig`](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/arch/arm64/configs/beyond2lte_defconfig).
- Board: [`arch/arm64/boot/dts/exynos/exynos9820-beyond2lte.dts`](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/arch/arm64/boot/dts/exynos/exynos9820-beyond2lte.dts),
  compatible `samsung,beyond2lte`, `samsung,exynos9820`.
- The [build guide](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/Documentation/beyond2lte/build-and-release.md)
  specifies Linux, LLVM/Clang/LLD 17, `ARCH=arm64`, and `Image modules dtbs`.
  Use an ARM64 Linux builder for the Nix package; the available Mac can drive
  it. Neither a Linux builder nor a Samsung build was exercised in this task.

The reason to prefer this tree is its explicit native Debian/UEFI path and
exact-SM-G975F hardware records, plus source for the board and essential
drivers. Android HALs and Android userspace are not required by that design.
Its [status record](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/Documentation/beyond2lte/STATUS.md)
distinguishes measured, partial and unmeasured features. These are the other
project's reports, not independent tests on this phone. The reported running
kernel revision differs from the inspected repository head; do not label the
selected commit hardware-tested here.

## Exact-device match and remaining differences

A targeted, read-only ADB query against the privately bound Samsung confirmed:

| Property | This phone |
| --- | --- |
| Model | `SM-G975F` |
| Bootloader | `G975FXXSGHWC2` |
| Hardware | `exynos9820` |
| Board revision | `26` |
| Selected stock DTBO | `9` |
| Android `MemTotal` | `7,597,912 kB` |

Download Mode previously identified 8 GB physical RAM. The candidate's
[bring-up evidence](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/Documentation/beyond2lte/bringup-evidence.md)
also describes revision 26 / stock overlay 09, but its principal test unit
has 12 GiB RAM and 1 TB storage. That board match is useful, not sufficient
proof of compatibility with this 8 GB / 128 GB phone.

The candidate's [early memory fixup](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/arch/arm64/mm/init.c)
reads the boot firmware's DRAM count and only adds the extra banks for the
12 GiB value. It does not unconditionally grant an 8 GB model 12 GB. Still
audit the bootloader-provided memory map and all secure-world, framebuffer,
ECT and debug reservations before a device trial. The
[common DTS](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/arch/arm64/boot/dts/exynos/exynos9820-common.dtsi)
contains those reservations, including the 8 GB `el2_earlymem` area.
Do not copy another unit's memory map, identifiers or calibration files.

## Hardware evidence relevant to the first shell

All entries below summarize the candidate's pinned
[status record](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/Documentation/beyond2lte/STATUS.md).
None is a native-Linux verification on our phone.

| Area | Reported evidence and consequence for this project |
| --- | --- |
| Boot/CPU/RAM | Native Linux 7.3.8 boots on an SM-G975F; validate our 8 GB map separately. |
| Display/touch | 1440×3040 output, blank/wake and touch reported. Use a simple visible boot marker before adopting a compositor. The physical touchscreen damage remains. |
| USB device mode | Networking/SSH reported on 7.2; host enumeration remains an open check in the current status. Treat Mac USB networking as a first milestone, not established support. |
| Wi-Fi | BCM4375 PCIe / brcmfmac operation reported. Firmware, NVRAM and CLM provisioning need separate review; avoid making Wi-Fi the only way to diagnose the first boot. |
| Battery/charging | Gauge and wired PD charging reported. Recheck charge/current/temperature on this phone; USB attachment alone does not establish charging. |
| Storage | UFS operation and load testing reported on the other unit. The first NixOS initramfs should not require internal-storage access. |
| Suspend | Partial; short 7.2 sleep tests, desktop suspend disabled. Disable automatic suspend in the first trial. |
| Later peripherals | Camera capture is reported, but audible speaker playback, SIM calls/data and several other user-visible functions remain partial or unmeasured. They are outside the first-shell milestone. |

The defconfig includes DWC3, configfs gadget ACM/NCM/RNDIS, MAX77705
Type-C/extcon, S6SY761 touch and the DECON driver. A configured gadget still
needs userspace setup, correct Type-C routing and host enumeration. The
[recovery notes](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/Documentation/beyond2lte/recovery/README.md)
describe a MAX77705 routing issue and historical userspace workaround;
prefer the kernel driver after review instead of copying raw I2C writes.

## Boot chain: preserve Samsung's primary loaders

The [postmarketOS Exynos 9820 page](https://wiki.postmarketos.org/wiki/Samsung_Exynos_9820_(samsung-exynos9820))
describes Samsung S-Boot initializing the hardware, ignoring Android image
command-line/offset fields and not accepting the mainline DTB directly.
Its solution is a secondary U-Boot payload packaged as an Android `boot.img`.
The candidate's build guide describes:

`Samsung primary bootloaders → U-Boot payload in BOOT → UEFI/systemd-boot → Linux + DTB + initramfs`

This retains the manufacturer bootloader partitions. Installing that payload
would still replace the Android BOOT partition and require a separately
reviewed custom-image/AVB/unlock plan. It is not a write-free boot method.
The published installation flow uses custom recovery, developer vbmeta and
userdata writes; it is not our installation procedure. Preserve stock
RECOVERY where possible and never use a whole CSC package, PIT replacement,
or the other project's disk layout to establish an EFI system partition.

The associated [chiffathefox U-Boot fork](https://github.com/chiffathefox/u-boot/tree/c07be9b63f378aeed1e4c2bdf24e5243d5e24b70)
was inspected at `c07be9b63f378aeed1e4c2bdf24e5243d5e24b70` as a
**boot-chain reference**, not a selected deployment binary. Its
[`exynos9820_defconfig`](https://github.com/chiffathefox/u-boot/blob/c07be9b63f378aeed1e4c2bdf24e5243d5e24b70/configs/exynos9820_defconfig)
includes all three S10 DTBs in a FIT, despite naming `beyond1lte` as the
default. [Board selection](https://github.com/chiffathefox/u-boot/blob/c07be9b63f378aeed1e4c2bdf24e5243d5e24b70/board/samsung/exynos-mobile/exynos-mobile.c)
uses the preceding loader's model/revision arguments, including a `G975`
match. Validate exact-model selection rather than trusting the default.
Fastboot config symbols are present, but the board's `misc_init_r()` returns
before its fastboot setup call. Symbols alone do not demonstrate USB boot.

**No temporary RAM-load route from stock Download Mode was verified.**
Fastboot exposed by an already installed custom U-Boot would not solve that
initial entry problem. A RAM-root NixOS payload also does not make the entire
boot process write-free: audit U-Boot environment/EFI-variable persistence,
boot counters, `misc` access and drivers before calling a trial read-only.

Offline inspection of the saved, verified stock `boot.img.lz4` found Android
header version 1, page size 2048, kernel payload 45,053,964 bytes and zero
ramdisk bytes. The decoded file and recorded BOOT capacity are both
57,671,680 bytes. These are format observations, not proven custom-image
parameters; they do not show that Samsung will accept an arbitrary image.
Keep stock DTB/DTBO/RECOVERY and the restore kit available.

## NixOS configuration changes to design

Do not use the source defconfig unchanged:

1. It explicitly disables `CONFIG_FHANDLE`. Enable it: systemd lists it
   for libudev and mount handling in its [requirements](https://github.com/systemd/systemd/blob/main/README).
   Resolve the final config and check cgroups, namespaces, devtmpfs, proc/sysfs,
   inotify, epoll, timerfd, seccomp and UNIX networking against the systemd
   version actually pinned by Nixpkgs.
2. The defconfig does not explicitly enable `CONFIG_BLK_DEV_INITRD`.
   Its [Kconfig declaration](https://github.com/omnipha/linux-samsung-s10-exynos9820/blob/bc353555b73369c408ef60a458525eda30f6bc1a/init/Kconfig)
   has no default-on setting. Explicitly enable initramfs support and the
   selected decompressor, then check the resolved `.config`. Also require
   EFI/EFI stub for the proposed UEFI path. Do not infer the generated
   configuration from the presence or absence of a defconfig line alone.
3. Initially use a gzip initramfs, or explicitly validate XZ CRC32 if using XZ.
   The other project's recovery notes report a CRC64 XZ boot failure.
   Include all early drivers/modules needed for USB and the visible marker;
   keep Image, DTB, modules and initramfs tied to the same build.
4. Build a minimal NixOS/systemd RAM root, with no Android init or HALs.
   Disable storage automounting, swap/resume, GPT auto-discovery and automatic
   suspend. Evaluate disabling UFS in the first kernel/DTB entirely; do not
   assume a read-only root prevents lower-level storage writes. Any U-Boot
   storage access must be reviewed separately.
5. Leave Wi-Fi, modem, audio, camera, sensor firmware and calibration outside
   the first milestone. Later, obtain needed files privately from the matching
   stock kit or a permitted read of this unit, check licenses and hashes, and
   establish UK regulatory configuration before radio testing. Do not import
   another device's NVRAM or upload private firmware in a public Nix output.

The initial build output should contain **Image, the exact S10+ DTB, matching
modules, a minimal initramfs, resolved config and a source/toolchain/hash manifest**.
It should expose no flash command and make no device connection during Nix
evaluation or build. Android boot packaging and any U-Boot payload remain a
separate design task. Preserve upstream authorship, SPDX and license files.

## Other sources considered

- [Redminote11tech/exynos9820-mainline-android](https://github.com/Redminote11tech/exynos9820-mainline-android/tree/57815ef7944a52d75b0ece090408ace9b8993e37),
  commit `57815ef7944a52d75b0ece090408ace9b8993e37`: useful exact-S10+
  driver research, but its documented product boots Android 16 with HALs,
  KernelSU and `/cache` overlays. Do not import that runtime or treat its
  Android feature reports as NixOS verification.
- [gangg111/S10Plus_Linux](https://github.com/gangg111/S10Plus_Linux/tree/b194b70acf90c0f2d0b9b312aa0f6288cf0a710c),
  commit `b194b70acf90c0f2d0b9b312aa0f6288cf0a710c`: an exact-SM-G975F
  alternative with kernel/U-Boot patch series and a Droidian adaptation.
  Useful for cross-checking boot and driver work, but its ready-made images
  and userdata installation are not the independent NixOS target. Its generic
  assurance of return to stock does not replace our recovery evidence.
- [LineageOS downstream kernel](https://github.com/LineageOS/android_kernel_samsung_exynos9820/tree/a412cfaf86b980ce35cae96a35f678c8ea551575),
  commit `a412cfaf86b980ce35cae96a35f678c8ea551575`: Makefile reports
  `4.14.356-openela-rc1`. Keep as a Samsung driver/board reference. It is
  not the selected native NixOS baseline, nor proof of an exact match to our
  stock firmware source.
- The generic postmarketOS wiki provides useful secondary-U-Boot history.
  Direct requests for the guessed old per-device/testing package paths
  returned 404; no current pmaports package pin was verified. Do not turn
  those missing paths into a claim that a port does not exist.

## Next steps and device gates

Proceed with a pinned, offline kernel build and a resolved-config audit, then
validate the exact DTB and minimal NixOS closure. This is authorized build
work and can happen while the phone remains stock and locked.

Before any custom boot: complete an OS-independent stock restore readiness
procedure, review the exact custom-image/AVB and U-Boot packaging, audit the
8 GB memory/reserved regions and all persistent writes, and retain physical
Download Mode as the fallback. Resolve `KG: Prenormal` through supported
device behavior; this research establishes no bypass. Unlocking, custom boot
and any irreversible Knox change still require separate authorization.
The successful stock-to-stock rehearsal does not yet prove recovery from
NixOS, a changed userdata filesystem or a damaged recovery path.
