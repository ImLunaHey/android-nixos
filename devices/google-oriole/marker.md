# Oriole execution marker

**PID 1 and the Pixel restart handler ran on the phone. Fastboot entry
failed.** The [revised test](#revised-marker-test-2026-12-12) left a
console record of the request and the reset. Stock Android returned on A.
The [first test](#pixel-6-test-2026-12-12) remains inconclusive.

## What the marker means

On the inspected Pixel, [PID 1](usb.c) checks the board, loads the restart
providers and verifies all five driver bindings, including `pixel-reboot`.
It waits at least 15 seconds and now requires evidence that the battery
storage lookup has finished before asking for the stock bootloader.
It uses a monotonic deadline, starts the delay before
18 seconds of kernel uptime and rejects completion at or after 35 seconds.
The normal error paths and the 45-second timer request an ordinary restart.
The timer cannot recover a halted kernel.

This test changes the restart destination. The [Linux restart syscall](https://android.googlesource.com/kernel/common/+/fa1d6308d1fe/kernel/reboot.c)
passes the fixed `bootloader` command to the kernel. Google's
[GS101 reboot driver](https://android.googlesource.com/kernel/google-modules/power/reset/+/ae088532b5e965536723b6b649b42a5b90717287/pixel-gs101-reboot.c)
can record the mode in power-management hardware and battery-management
storage. A temporary boot can therefore have effects beyond RAM. No
partition flash, special verification flags, storage mounts or slot change
are part of this marker.

## Pixel 6 test, 2026-12-12

The Mac verified the recovery kit, the matching stock kernel and the
33,192-byte marker ramdisk before one temporary boot. Fastboot accepted
the 64 MiB image. No further boot command was issued. The observer flagged
a change of USB mode. Mac USB history showed a Fastboot disconnect at
21:22:01.279 UTC and Android ADB reconnecting at 21:22:43.614 UTC.
The same Pixel returned after 42.335 seconds without an intervening
Fastboot connection.

The [restart-only test](restart.md#restart-only-ram-boot-2026-12-12)
had a 27.93-second USB gap. The difference of about 14.4 seconds fits
the 15-second delay. One comparison cannot rule out startup variability.
There was no Fastboot entry reason to check after this test.

ADB confirmed a new Android boot, completed startup on A, the same
firmware and kernel, an unlocked bootloader and 100% charge. The raw
boot reason was `reboot` and Android reported `bootloader`, as in the
restart-only test. Neither reported a watchdog. The previous console,
previous kernel log buffer and `SYSTEM_LAST_KMSG` offered no direct
evidence of the bindings or the reboot target. The following hashes
identify the original test with a fixed delay.

| Artifact | SHA-256 |
| --- | --- |
| Marker ramdisk | `e4883ef21ae7d12848c0fa4c285af10556a45bab667f58676fe38c8a18519574` |
| RAM boot image | `e0c0a72482f64daa7dbf4409818d83c33327fc4851a3de6e2986d465c15e9297` |

## Why the destination may have been lost

The command matches the [GS101 driver](https://android.googlesource.com/kernel/google-modules/power/reset/+/ae088532b5e965536723b6b649b42a5b90717287/pixel-gs101-reboot.c#128).
`bootloader` selects mode `0xfc`, as seen on an earlier stock reboot.
`fastboot` selects a different mode, `0xfa`.

The merged stock device tree declares one battery EEPROM reference,
`google_bms/google,bee-name` = `5-00500`, and no `google,gbms-providers`.
Stock Android has the I²C controller and `at24` drivers. The marker omits
both. [Google's storage registry](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/gbms_storage.c#1118)
retries the lookup 100 times at 200 ms intervals before registering a
placeholder. This takes roughly 20 seconds from driver initialization.
While the reference is pending, [unhandled storage requests](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/gbms_storage.c#298)
can return `-EPROBE_DEFER`. That includes the reboot-mode tag (`RSBM`)
even if the EEPROM has no role in storing it.

The [reset handler](https://android.googlesource.com/kernel/google-modules/power/reset/+/ae088532b5e965536723b6b649b42a5b90717287/pixel-gs101-reboot.c#175)
treats every read result except `-ENOENT` as evidence of support.
A failed write leaves that decision intact. Inspection of the stock
`pixel-reboot.ko` confirmed the comparison with −2 and the shared flag
controlling the extra write and reset choice. The stock `google-bms.ko`
contains both deferred error paths, the retry counter and the exact log
format below. The linked sources are references for these binaries.

A host simulation ran the reference functions with hardware calls stubbed,
a cache miss, one provider, no other handler for `RSBM` and a default
non-warm restart. An earlier stock log reported PMIC ID `0x05`, consistent
with [EVT1](https://android.googlesource.com/kernel/google-modules/soc/gs/+/204078758737776959ecc85c527a00fd2cabb62f/drivers/mfd/s2mpg10-core.c#410).

| Provider state | RSBM read | Power controller mode | RSBM write | Reset selected |
| --- | --- | --- | --- | --- |
| Pending | −517 (deferred) | `0xfc` | −517 (deferred) | Cold |
| Placeholder registered | −2 (absent) | `0xfc` | Skipped | Warm |

The cold reset could lose the mode when the extra write fails. The
simulation cannot establish which path ran on the phone, whether the
controller retained the mode or what the bootloader read.

## Waiting for the provider

The revised marker checks the device tree and reads kernel records locally
from a nonblocking kmsg descriptor. It requires this exact kernel error
message before 35 seconds of monotonic uptime.

```text
google_bms: gbee 5-00500 lookup failed, dummy=0
```

The lookup failure is expected. Zero means the driver successfully
registered its placeholder. A different provider, missing record, log
read failure or deadline expiry sends the probe down the ordinary restart
path. The marker adds no EEPROM driver, exports no log records and makes
no direct register writes. The kernel still controls the actual reset.

The 34,521-byte `oriole-marker` ramdisk used in the revised test had SHA-256
`bf77e81ef9286a75c96f70d020aa096140eed409a7432e444336edd21a291eda`.
The later ordinary restart change updated the shared diagnostic messages.
The current marker build therefore has a different hash.

## Revised marker test, 2026-12-12

One temporary boot used the verified ramdisk above and the stock kernel.
The Mac unpacked and compared both payloads and verified the unsigned
hash footer with rollback index 1772668800 and zero flags. SHA-256 of
the 64 MiB image was
`4c144662204e923253353291d55ad5aa11a61cbe05a99c0122cc4e041da37a71`.
Fastboot accepted the upload and boot request. No further boot command
was sent. The observer timed out after 45 seconds. Mac USB history showed
Fastboot detach at 21:58:15.268 UTC and Android USB enumeration at
21:59:08.440 UTC, a gap of 53.172 seconds without a Fastboot connection.

The same device returned on the same port. Android exposed the previous
console at `/sys/fs/pstore/console-ramoops-0`. The private copy contains
the following events in kernel uptime order.

| Seconds | Observation |
| ---: | --- |
| 0.317 | The marker ran as PID 1 and passed the board check. |
| 0.388 | All restart binding checks passed, including `pixel-reboot`. |
| 20.785 | Google BMS registered the placeholder for `5-00500`. |
| 20.789 | PID 1 saw the record and requested `bootloader`. The RSBM read returned −2. The driver logged the requested command. |
| 20.793 | Linux logged a restart with command `bootloader`. |
| 20.802 | The Pixel restart handler announced a SoC reset. |

The console spans multiple stages. The initial Android-to-Fastboot
transition had a `bootonce-bootloader` message and an explicit Fastboot
entry. After the marker, the embedded debug snapshot recorded
`SYSTEM_SWRESET_SYSTEM` (0x80) and `Bootloader` (0xfc). The subsequent
loader's own reboot information showed `PIN_RESET | PO_RESET` (0xc0000),
`Normal Boot` (0x0) and an empty bootloader message. Its slot decision
accepted A. The snapshot also reported a previous AVB verification error
for `boot`. The unsigned diagnostic demonstrably executed.

Waiting resolved the deferred lookup in this run. It was insufficient to
produce a Fastboot stop. The [reset investigation](reset.md) compares both
consoles with the exact stock bootloader and identifies a likely second
reset in firmware. A separate [ordinary restart test](restart.md#timed-ordinary-restart-2026-12-12)
subsequently passed. The USB gadget remains unverified.

## How to interpret a device test

Follow the [recovery requirements](../../docs/recovery.md). Never flash
this image. For an authorized RAM test, begin
with one verified Oriole in bootloader Fastboot. Start the observer before
the transfer and avoid button presses or other reboot commands.

```sh
python3 devices/google-oriole/watch-marker.py
```

The [observer](watch-marker.py) reads the Mac USB registry. It sends no
phone commands and prints no serial numbers. It requires the same Fastboot
serial and port after a 15–45 second absence. This provisional window
includes bootloader overhead. An earlier rejected image returned in 1.84 s.
An ambiguous device, missed samples, a different mode or an out-of-window
return leaves the test inconclusive.

For a candidate, record the Fastboot entry reason, identity, firmware,
active slot and both slots' flags. Expect `reboot bootloader` and unchanged
state. Return to stock with **Start** after recording the observations and
confirm Android completes boot. Check for a watchdog reset and save any
available previous console privately. The target and delay together are
supporting evidence. A delayed bootloader fallback could mimic the signal.
Do not declare the ordinary restart path verified from this observation alone.

## Host checks

On ARM64 Linux with the pinned Nix inputs, a C compiler and Python 3, run
the following from the repository root.

```sh
nix build .#oriole-marker -o result-marker
sh devices/google-oriole/check-usb-board.sh
python3 devices/google-oriole/test_marker.py
```

The board script runs the [C test](check-marker.c) with a simulated clock,
PID, kernel messages and reboot syscall. It checks the target, interruption,
early and late wakeups, timer bounds, PID guard, provider identity, log
priority, registration failures and missing records. Pass an already
overlaid stock DTB to the script to also check the actual properties
with `fdtget`. In QEMU the program checks the vendor files and
waits the full interval, then requests an ordinary virtual restart. Missing
modules prevent the delay. The [observer tests](test_marker.py) use
synthetic events. Neither test proves the physical driver can restart the SoC.
