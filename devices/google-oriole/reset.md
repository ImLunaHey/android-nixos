# Why Oriole returned to Android

**The strongest explanation is a second reset in firmware.** The
[revised marker](marker.md#revised-marker-test-2026-12-12) got the
bootloader destination through the Linux restart and into the debug
snapshot. The next loader reported a power reset and normal boot.
The marker lacked the driver that can preserve the mode across that
transition. The exact branch taken between those records remains unobserved.

A later [one-time request in misc](fastboot-return.md) reached Fastboot
twice from RAM without relying on the reset target alone.

## Separating the console records

Each saved console includes the Fastboot session that launched the test,
the diagnostic kernel and the following loader. The loader prints a saved
debug snapshot (DSS) inside its own log. Its embedded timestamps belong
to an earlier stage. Counting every occurrence of `Bootloader` as a new
Fastboot session would give the wrong result.

| Record | [Earlier USB test](usb.md#previous-boot-console) | Revised marker |
| --- | --- | --- |
| Fastboot **before** the upload | Mode 0xfc, empty message, entered Fastboot | Mode 0xfc, `bootonce-bootloader`, entered Fastboot |
| Diagnostic kernel | Restart failed and halted | Pixel handler ran at 20.802 s |
| Embedded DSS reset | 0x1, APC watchdog | 0x80, software reset |
| Embedded reason and mode | 0xcbea, 0x0 | 0xcafe, 0xfc |
| Following loader reset | 0xc0000, pin and power-on reset | 0xc0000, pin and power-on reset |
| Following reason and mode | 0xcbea, 0x0 | 0xcafe, 0x0 |
| Outcome | Android | Android |

In the marker return, the embedded DSS block ends at 0.397 s on its
clock. The enclosing loader entered LK at 2.639 s and printed the block
at 2.790 s. The earlier USB test also has a separate DSS clock and a
2.640 s LK entry. The distinct watchdog signature in that control is
absent from the marker. The initial Fastboot session in the USB console
also demonstrates that an empty bootloader message alone does not prevent
Fastboot entry on this build.

## What the matching firmware does

Read-only inspection used `bootloader-oriole-slider-16.4-14548185.img`
from the [verified factory archive](stock-recovery.md), SHA-256
`2409df54bdffc86be6ec8d763d621a42adcabcdedf5f847fe39b7d7c2e456d66`.
The following are file offsets in the whole factory bootloader image.
They identify evidence for this build only.

- Early firmware near `0x4174` checks reset status against 0xc0000.
  Under additional conditions a different status can set the dump flag.
  The loader checks that flag at `0x9e4d0`. The flagged path around
  `0x9c1c4` collects DSS logs. The other path prints saved logs followed
  by its own reboot information near `0x9c218`.
- The loader checks dump handling before normal Fastboot dispatch at
  `0xab894`. Several outcomes, including disabled dumps, converge on a
  reboot at `0xabeec`. The matching halt routine at `0xa60c4` can take
  the power-reset path on supported boards. The reset controls match
  the stock Oriole device tree. The saved excerpt ends before the
  intermediate loader's final decision, so the specific outcome is unknown.
- Reason and mode are independent. The firmware can save the reason
  through `RSBR` at `0x9f700`. The mode reader at `0xa1a90` checks a
  separate `RSBM` value. On supported hardware it can restore a valid
  mode after a power reset, then consume the validity flag. It skips
  that restore for reset status 0x80 or 0x1. The mode setter at
  `0xa1aec` can save a valid mode. The dump reboot call above does
  not itself call that setter. A surviving reason of 0xcafe gives no
  assurance that mode 0xfc survived.

## Why the marker differs from stock

The [GS101 handler](https://android.googlesource.com/kernel/google-modules/power/reset/+/ae088532b5e965536723b6b649b42a5b90717287/pixel-gs101-reboot.c#175)
chooses a software reset when the mode tag is absent. The marker observed
−2 (`ENOENT`) and the snapshot confirms a software reset. The handler
still set the controller mode but skipped the extra mode save.

The [MAXQ storage driver](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max77759_maxq.c#387)
handles the reboot tags. Its registration is separate from the EEPROM
placeholder the marker waited for. The stock vendor module
`max77729-pmic.ko` contains the MAXQ storage callbacks and RSBM tag.
On this phone Android has the `max777x9-pmic` driver bound at `12-0066`
and exposes the MAXQ log device. The marker loads neither this module
nor its fuel-gauge dependency. No scratch contents were read. The
actual value available to the final loader is unknown.

## Implications for the port

The saved PID 1 and handler messages already answer the execution
question. Use the previous console as evidence when available. Treat a
missing console as inconclusive. A repeat Fastboot stop is unnecessary
for an ordinary restart test.

The separate [ordinary restart test](restart.md#timed-ordinary-restart-2026-12-12)
passed with the same driver checks and provider timing. Both reset
records showed normal mode. Avoid adding the PMIC driver solely for a marker. Its
[probe](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max77729_pmic.c#1245)
can change power-management settings. No bootloader message, PMIC
scratch write, firmware modification or new phone boot was used for this
investigation. Follow the [recovery requirements](../../docs/recovery.md).
