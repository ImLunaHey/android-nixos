# Pixel 6 restart investigation

**The [timed ordinary restart](#timed-ordinary-restart-2026-12-12) passed
once on the inspected Pixel 6.** The console confirms PID 1, driver binding,
the provider wait and the Pixel reset handler. Android completed startup on A.
The USB gadget and charging during the diagnostic remain unverified.

## Evidence from the failed RAM boot

The [previous console](usb.md#previous-boot-console) showed Linux entering
`/init` at 0.318 s. At 3.321 s it logged `Restarting system` followed 38 µs
later by `Reboot failed -- System halted`. Android reported
`watchdog,apc,early` on the following boot. USB timing alone cannot
distinguish a watchdog reset from a normal restart.

The [kernel reboot syscall](https://android.googlesource.com/kernel/common/+/fa1d6308d1fe/kernel/reboot.c)
maps the diagnostic's ordinary restart to `kernel_restart(NULL)`. The
[ARM64 restart function](https://android.googlesource.com/kernel/common/+/fa1d6308d1fe/arch/arm64/kernel/process.c)
prints the failure only after the kernel restart handlers return. This places
the failure inside the kernel. The three-second delay matches the diagnostic's
error branch. The later 45-second timer cannot recover a halted kernel.

The boot log shows PSCI 1.1 and no EFI runtime services. The kernel includes a
[PSCI restart handler](https://android.googlesource.com/kernel/common/+/fa1d6308d1fe/drivers/firmware/psci/psci.c)
at priority 129. Google's [GS101 driver](https://android.googlesource.com/kernel/google-modules/power/reset/+/ae088532b5e965536723b6b649b42a5b90717287/pixel-gs101-reboot.c)
registers a board-specific handler at priority 130, ahead of PSCI. It calls
the power-management firmware and initiates a SoC reset. The Google driver
source is a reference for this device family. Its exact revision in
`CP1A.260305.018` has not been established.

The stock vendor ramdisk contains `pixel-reboot.ko`, its restart registration
symbols and the `google,pixel-reboot` device alias. The matching merged device
tree provides this device and its PMU system controller. Android's driver
link confirmed a successful binding. The original test omitted that module
and its dependency `google-bms.ko` entirely. The board check could also end
the test before any module loaded. The console cannot identify every handler
that ran, so hardware validation remains necessary.

## Host-tested change

Build on ARM64 Linux with `nix build .#oriole-restart -o result-restart`.
The output is a generic ramdisk for packaging with the stock kernel. It uses the same
[static init](usb.c) as the USB test with the USB path compiled out.

The restart build checks 17 vendor module files, including the 10 modules
in the restart driver's dependency chain and seven platform support modules.
It loads the providers first, checks the ACPM, IPC, I²C and S2MPG10 bindings,
then loads the Pixel driver and checks its binding. All five expected sysfs
links were observed on the restored phone. Those paths are specific to this
build. The USB build adds 28 modules only after restart preparation succeeds.
On failure, init logs the check, skips USB and requests an ordinary restart.
If the handler is unavailable, that request can still halt the phone.

The diagnostic does not load a storage or watchdog driver or request a
special reboot mode. The stock drivers interact with power-management
hardware. Google's reboot notifier reads battery-management storage and can
write reboot modes for specific commands. A RAM boot cannot guarantee that
all firmware and driver activity is volatile.

## Verification and limits

- Checked all hard dependencies against the matching vendor `modules.dep`.
  Optional preloads `exynos-el2` and `vh_i2c` were absent from the module
  archive. The revised marker later passed the binding checks on the phone.
- Ran [board checks](check-usb-board.sh) with the merged DTB and negative
  fixtures, including a missing PMU and a broken driver link.
- ARM64 QEMU ran the restart-only and USB builds with the matching kernel and
  vendor ramdisk. The former skipped ACM and the latter reached ACM setup.
  Omitting the vendor ramdisk produced a logged missing-module error. QEMU
  checks files and uses its virtual reset path. It never inserts Pixel modules.

## Restart-only RAM boot, 2026-12-12

One authorized Fastboot RAM boot used the matching stock kernel, a
32,719-byte restart-only ramdisk, header v4 and an unsigned hash footer
with the stock rollback index and zero flags. The host checked the package,
unpacked both payloads, compared them to the inputs and ran them in QEMU
with the stock vendor ramdisk. The USB test was excluded.

| Artifact | SHA-256 |
| --- | --- |
| Restart ramdisk | `fdd411df8a4b6c4cad916a26dc3c555bf5062605c0702bae872fab1280e68a63` |
| 64 MiB RAM package | `0eefe422738c0a0f6b0797ae56968c1646929752cd1b30ab6737ebe53a73a2b4` |

Fastboot accepted the transfer and boot. Measured from the start of the
request, USB detached at 1.68 s and Android USB returned at 29.61 s. The
host issued no further reboot command. ADB confirmed a new boot, stock
startup complete on A, the same build, kernel, radio and bootloader, and
100% charge. The bootloader remained unlocked.

`ro.boot.bootreason` was `reboot`, while `sys.boot.reason` was `bootloader`.
Neither reported a watchdog. [Android bootstat](https://android.googlesource.com/platform/system/core/+/refs/heads/android16-release/bootstat/bootstat.cpp)
can use the last saved reboot request for a generic reboot. The earlier
request to enter the bootloader could account for that value.
[Android's boot reason documentation](https://source.android.com/docs/core/architecture/bootloader/boot-reason)
leaves memory retention unspecified for `reboot`.

The previous console file was absent on direct reads after reconnection.
Neither the previous kernel log buffer nor Android's `SYSTEM_LAST_KMSG`
provided a record. **Return to Android confirmed. Restart handler execution
inconclusive.** There is no direct evidence of the board check, driver
binding or restart request from this test. A successful return alone could
also result from the bootloader falling back to stock.

The first [execution marker](marker.md) produced a longer USB gap
without the expected Fastboot stop. The revised marker reached the
handler and recorded a software reset with mode 0xfc. The loader then
reported a normal boot.

## Timed ordinary restart, 2026-12-12

The restart-only build now shares the [marker timing](marker.md#waiting-for-the-provider).
After the five binding checks, PID 1 starts a 15-second minimum delay
before 18 seconds of monotonic uptime. On hardware it must also see the
exact Google BMS placeholder registration before 35 seconds of uptime.
It then returns to the ordinary `RB_AUTOBOOT` call. Failure and the
independent 45-second timer still request an ordinary restart, so a return
to Android alone cannot establish that the timing checks passed.

The board script tested both builds with simulated events and the merged
stock device tree. QEMU restarted after the delay with stock vendor files
and took the error path without them. The Mac verified both unpacked
payloads, the header v4 image and the unsigned hash footer with stock
rollback index 1772668800 and zero flags.

| Artifact | SHA-256 |
| --- | --- |
| 34,440-byte restart ramdisk | `e05f5a1e03599d6be0be15585db7d860a597d75319e39242b8a54ac89b1bc8da` |
| 64 MiB RAM package | `cbd8a2c2cde041003debc83b5a32afea0a9c96179b07c6c7da122a40ea61d6b0` |

Fastboot accepted one temporary boot at 22:06:58 UTC. No further reboot
command was sent. The same Pixel returned on the same Mac USB port after
an observed 52.615-second absence. The previous console was readable at
`/sys/fs/pstore/console-ramoops-0`. Times below are kernel uptime.

| Seconds | Console evidence |
| ---: | --- |
| 0.326 | Restart diagnostic reached PID 1. |
| 0.397 | Pixel restart driver bound and minimum delay started. |
| 20.794 | Google BMS registered its placeholder. |
| 20.799 | Timing checks passed. PID 1 requested an ordinary restart. The RSBM lookup returned −2 as expected. |
| 20.802 | Linux logged `Restarting system` without a target. |
| 20.812 | The Pixel restart handler announced a SoC reset. |

The embedded software reset (0x80) and the following loader's power
reset (0xc0000) both reported normal mode (0x0). There was no timer
fallback, halt, watchdog report or second Fastboot entry. Android again
reported raw reason `reboot` and system reason `bootloader`. The console
distinguishes the initial Fastboot entry from the successful ordinary
restart. See the [device checks](inspection.md#timed-ordinary-restart-2026-12-12).

This verifies one run with the tested module set. The original test lacked
a console, so the effect of timing alone remains unknown. Follow the
[recovery requirements](../../docs/recovery.md) for any further device work.
