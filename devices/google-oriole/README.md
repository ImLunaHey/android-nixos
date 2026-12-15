# Google Pixel 6

See [local NixOS stage 2](permanent.md) for persistent system and user
packages, or [temporary stage 2](full.md) for a RAM-only session. The
hardware builds use the Google kernel supplied with CP1A.260305.018.

- Device: Pixel 6 (not Pixel 6 Pro or 6a).
- Codename: `oriole`.
- SoC: Google Tensor GS101.
- Architecture: AArch64.
- Linux 7.3.8 and the upstream Oriole device tree are the initial lab baseline.
- [Hardware inspection and recovery status](inspection.md). A stock full OTA
  succeeded on the locked phone. The unlocked phone booted Android on A
  after a targeted stock boot restore. Stock Recovery reset userdata and
  Android reached Welcome. The full factory script remains untested.

Follow the [recovery requirements](../../docs/recovery.md). Preserve the stock
bootloader and partition table. Verify compatible firmware and both bootloader
slots against Google's anti-rollback guidance before any experiment. Investigate
temporary RAM boot first. This Pixel ran the [NixOS stage-1 interface](interface.md)
from RAM with a working touchscreen and display. The [live build](live.md)
adds a power menu, side-button display sleep and wake, and a 60-second
display timeout. The [network builds](network.md) add an HTTPS check
and optional SSH with one paired key. Both worked from RAM and after
the boot-only update to the installed system. A separate [suspend-to-idle test](live.md#system-suspend)
resumed on the Pixel after about eight seconds. A later
[deep sleep test](deep-suspend.md) verified firmware sleep and RTC wake
after the non-USB power domains synchronized. In the
[interactive trial](inspection.md#interactive-deep-sleep-trial-2026-12-13),
the display woke automatically after about 7–8 seconds and touch worked.
The session has no fixed deadline. The full NixOS image
has only run in QEMU.

Google documents booting the Pixel 6 to a shell with upstream Linux drivers.
That is a starting point for boot work, not evidence that every phone peripheral
works. Compare the GS101 patches used by postmarketOS if a driver is missing.

## Installed system

The [combined installation](combined.md) booted twice from slot A and
restored Sketch and ink on the second boot. The phone was left running
NixOS stage 1. The volume is unencrypted. Recovery after changing both
partitions remains untested.

## Build and test on the host

In the [storage rehearsal](persistence.md) two RAM boots shared the
same unencrypted ext4 volume on the Pixel. Sketch restored the drawing
and selected ink. Google’s boot image stayed in place.

See the [installation notes](install.md) for the paired boot and
userdata images, emulator tests and recovery requirements. The
[slot A acknowledgment](slot-success.md) has a separate opt-in build.
The [installed boot trial](boot-trial.md) reached the NixOS interface
from storage and read the metadata. Google’s boot image was restored.
The [one-time Fastboot request](fastboot-return.md) worked twice from
RAM and in installed trials with A pending and successful.
[Fastboot confirmed the acknowledgment](inspection.md#installed-boot-acknowledgment-2026-12-13)
before stock restoration. In a later [two-boot test](inspection.md#consecutive-installed-boots-2026-12-13),
the second NixOS startup saw A already successful with two tries left. The
[offline planner](plan-install.py) has no device write mode.

For the experiments with the installed Linux kernel, see the
[temporary boot diagnostic](handoff.md), [USB test results](usb.md),
[restart investigation](restart.md), [execution marker](marker.md) and
[native display test](display.md). The [touch diagnostic](touch.md)
extends the display test with interactive drawing and multi-touch.

Run from the repository root on ARM64 Linux with flakes enabled. These outputs
are loose files for host tests. Neither is a Pixel boot image. Keep the phone
disconnected from the test environment.

```sh
nix build .#oriole-lab -o result-lab
nix build .#oriole-probe -o result-probe
```

The lab build uses the NixOS netboot module to carry a compressed Nix store in
RAM with a tmpfs root. It reaches a login prompt without a disk. The full
initramfs is about 482 MiB, larger than this phone's Fastboot download limit.
QEMU creates its own virtual device tree. Passing the Oriole DTB to QEMU would
describe the wrong machine.

With `qemu-system-aarch64` installed, run the following commands separately.
Exit the lab console with Ctrl+A then X after seeing `oriole login:`.

```sh
qemu-system-aarch64 -machine virt,accel=tcg -cpu max -smp 2 -m 2048 \
  -nodefaults -display none -serial mon:stdio -nic none -no-reboot \
  -kernel result-lab/Image -initrd result-lab/initrd \
  -append "$(cat result-lab/cmdline) console=ttyAMA0"

qemu-system-aarch64 -machine virt,accel=tcg -cpu max -m 768 \
  -nodefaults -display none -serial stdio -nic none -no-reboot \
  -kernel result-probe/Image.gz -initrd result-probe/initrd \
  -append 'console=ttyAMA0 loglevel=4 panic=1'
```

The smaller probe pairs the same kernel with a BusyBox initramfs. On QEMU it
checks module resolution without loading the hardware drivers, prints a marker
and powers down. On an Oriole device tree it would try to send a fixed message
over USB serial, then request poweroff. It omits the modular Exynos UFS driver
and mounts only devtmpfs, proc and sysfs. No shell listens on USB.

The roughly 27 MiB probe leaves room for further work. Device tree handoff,
vendor boot compatibility, temporary boot support, USB, poweroff and charging
still need hardware validation. File size alone cannot establish compatibility.

References:

- [Google's Pixel kernel documentation](https://source.android.com/docs/setup/build/building-pixel-kernels)
- [postmarketOS device package](https://gitlab.postmarketos.org/postmarketOS/pmaports/-/tree/main/device/testing/device-google-oriole)
- [postmarketOS GS101 kernel package](https://gitlab.postmarketos.org/postmarketOS/pmaports/-/tree/main/device/testing/linux-postmarketos-gs101)

The postmarketOS package pages were not accessible to the research tool during
initial setup; inspect their current contents and source revisions before use.
