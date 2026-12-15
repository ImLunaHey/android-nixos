# Offline Samsung NixOS build

This target builds Linux and a NixOS RAM root for SM-G975F (`beyond2lte`).
It does not connect to a phone, unlock it, install U-Boot or flash anything.
The output is not an Android boot image. Hardware boot remains untested.
See [kernel research](kernel-research.md) and [stock recovery](stock-recovery.md)
before planning a device trial.

## Build

Use Nix with flakes on ARM64 Linux, or a Mac with a configured ARM64 Linux
builder. Allow space for the kernel source, toolchain, build tree, Nix store
and RAM-image closure; the full build can require substantially more than
the final artifact size. Source and dependencies are fetched on the first
build. “Offline” here means independent of the phone, not that an empty Nix
store can build without network access.

```sh
nix build .#packages.aarch64-linux.beyond2lte-kernel -o result-samsung-kernel
nix build .#packages.aarch64-linux.beyond2lte-lab -o result-samsung-lab
```

The kernel input is pinned in [kernel.nix](kernel.nix), including the source
archive SHA-256. `flake.lock` pins Nixpkgs and the toolchain. The source's
guide names LLVM 17, which this Nixpkgs revision has removed; this package
uses Clang/LLVM 21 instead, with Nixpkgs' GNU target linker. Host helpers use
LLD and an explicit OpenSSL runtime path. The build records the compiler in
`source.json` and the resolved compiler/linker configuration in `kernel.config`.

The original source authors and license files are retained in the fetched
kernel source. No stock firmware, calibration dumps, personal keys or device
identifiers are copied into the public package.

## Contents and checks

The bundle contains:

- `Image`: uncompressed ARM64 kernel with an EFI stub.
- `beyond2lte.dtb`: the S10+ device tree with UFS, microSD and Wi-Fi PCIe disabled.
- `initrd`: gzip-compressed NixOS RAM image with the system closure.
- `lib/modules/`: modules matching the kernel release.
- `kernel.config`, `cmdline`, `source.json`, `validation.json`, `SHA256SUMS`.

The build runs [validate.py](validate.py), checking the resolved configuration,
ARM64 image header, exact board compatible, disabled storage/radio DT nodes,
every module's release and initramfs compression/CPIO contents, including
stage 1 and the embedded squashfs store. It records artifact sizes.
The stock BOOT partition is 57,671,680 bytes; that figure is only a comparison
point. These separate files have no reviewed Android packaging or load-address
plan and must not be written directly to BOOT.

The config explicitly enables `FHANDLE`, initramfs/gzip, EFI, systemd's core
kernel interfaces and the RAM filesystem stack. It disables SCSI/UFS, MMC,
ATA, NVMe, MTD, USB storage, device mapper, network block devices and swap.
EFI-variable filesystem access, persistent crash logging and the NVMEM sysfs
interface are disabled as well.
The disabled UFS/MMC/PCIe nodes are a second guard. The device tree preserves
the source's secure-world and framebuffer reservations; validating them
against this unit's bootloader handoff remains required.

## Runtime design, not a hardware result

[ram.nix](ram.nix) uses NixOS's netboot module: `/` and the writable Nix-store
overlay are tmpfs, and the read-only store is a squashfs image carried in the
initramfs. There is no disk root, persistent swap, GPT auto-discovery or
automounter. Automatic suspend and hibernation are disabled. No Wi-Fi,
Bluetooth, NFC, audio or camera stack is included in this initial kernel.
The netboot squashfs mount uses the board kernel's single-threaded
decompressor, without the generic module's unsupported `threads=multi` option.

[usb-console.sh](usb-console.sh) would run **inside NixOS after boot**, verify
`samsung,beyond2lte` and the expected single UDC, then expose an ACM serial
gadget. A local/USB root console logs in automatically for lab diagnostics;
no SSH server is enabled. The gadget uses a fixed, non-unique lab serial,
not the phone's identifier. Its creation fails if the controller does not
match or the gadget already exists. Mac enumeration and shell access have
not been demonstrated on this phone.

Disabling Linux storage drivers does not prove the entire boot chain is
write-free. Samsung's loaders and any future U-Boot payload run before this
kernel; firmware, EFI-variable and `misc` behavior still need review.
Charging, power-key behavior, shutdown and the damaged touchscreen also need
hardware validation. No claim of a recoverable native port follows from a
successful host build.

## Offline result, 15 December 2026

The full `beyond2lte-lab` target built successfully from this Mac using a local
ARM64 NixOS VM with four CPUs and 4 GiB RAM. Linux `7.3.8-beyond2lte-lab` was
compiled with Clang 21.1.8 and GNU ld 2.46; host helpers used LLD 21.1.8.
The NixOS closure is `27.05.20261209.a349d4b`, with systemd 262.2.

The bundle validator passed the config, board DTB, image header, all 12 module
releases, gzip/CPIO structure and embedded systemd/squashfs checks. The copied
bundle also passed all 33 SHA-256 checks. A cached `nix build --offline`
succeeded. `nix flake check --no-build --all-systems` passed, including the
existing Pixel configurations. Negative checks rejected missing initramfs
support, enabled SCSI and enabled EFI persistent logging.

The generated fstab contains only tmpfs, the RAM-carried squashfs and overlay.
The generated USB getty retains root autologin and waits for gadget setup.
These are inspections of build outputs, not observations of a running phone.

Artifact sizes are 30,050,816 bytes for `Image`, 372,906,124 bytes for `initrd`
and 115,724 bytes for `beyond2lte.dtb`. Recorded SHA-256 values:

```text
d797315caa421be6803313f891b1cb69942ed100fc183575dbfe4741dc780fdb  Image
278a334bc517030f66a905c9a97334b3c2efa9342351ddc4a4e11184f903b1cd  initrd
1ddebcf4d2331cc5188a87296a3bcf2663e84e12c3c247a012bae9fb3ba385e7  beyond2lte.dtb
```

The RAM image needs a separate, reviewed boot-chain/load-address design; it
cannot be treated as a stock-sized Android BOOT payload. No U-Boot payload or
Android boot package was built, and no phone connection, unlock or device write
was performed. Native boot, USB enumeration, charging and recovery from this
NixOS payload remain untested.
