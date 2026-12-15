# One-time return to Fastboot on Pixel 6

On 2026-12-13 the revised RAM diagnostic reached bootloader Fastboot
twice in a row without a button press on the paired `oriole` running
CP1A.260305.018. Both times the bootloader reported
`enter-reason: bootonce-bootloader`. Slot A was already successful.
The [installed trial](inspection.md#installed-fastboot-return-2026-12-13)
then reached Fastboot on its first attempt with A pending. Both tries
remaining after NixOS startup were still available in Fastboot.
Keep the [physical Fastboot route and stock kit](stock-recovery.md) available.

## Why the request goes in misc

During the [installed trial](inspection.md#installed-boot-trial-2026-12-13)
a restart targeting the bootloader started NixOS again and cost a retry.
The [earlier reset investigation](reset.md) also showed a restart target
disappearing across a reset. The new code leaves a one-time request in
storage before asking Linux to restart to the bootloader. It uses the
[Android bootloader message layout](https://android.googlesource.com/platform/bootable/recovery/+/refs/heads/main/bootloader_message/include/bootloader_message/bootloader_message.h#73)
and [AOSP reboot command](https://android.googlesource.com/platform/bootable/recovery/+/refs/heads/main/bootloader_message/bootloader_message.cpp#234)
from native Linux. It needs no Android userspace.

The [writer](boot-once.h) limits the request to the 32-byte command at
offset zero in `misc`. Android checks the first byte for a pending
command. This implementation also checks every remaining byte.

| Current command | Permitted write at offset zero |
| --- | --- |
| 32 zero bytes | 32 bytes containing `bootonce-bootloader` padded with zeroes |
| The identical padded command with only its first byte cleared | One byte, ASCII `b` |
| Anything else, including another pending request | None |

The paired boot selector validates the device and firmware. The service
requires wired power, at least 80% charge, battery and watchdog checks,
and a fresh match to the known slot record. It verifies the UFS path,
`sda3`, partition name, device number 8:3, 1 MiB size and 4096-byte
logical block size. A read-only plan precedes an exclusive open and
another full-block comparison. One write is allowed per session. The
service calls `fsync`, compares all 4096 bytes and repeats the comparison
after reopening read-only. Even a one-byte change can rewrite a sector.
Power loss could disrupt recovery. An uncertain result stops the request
without retrying, clearing the command or requesting a normal restart.

## Build modes

- **RAM diagnostic only.** Build `.#oriole-fastboot-check` and use
  `--fastboot-check` in place of `--boot-trial` in the
  [private packing procedure](boot-trial.md#offline-build). Never flash
  this automatic diagnostic. It requires the known successful A record
  and requests Fastboot at about 26 seconds. If blocked before writing
  with a successful startup record, it can restart into stock Android.
- **Boot-only trial.** Use **Power → Return to Fastboot → Confirm
  Fastboot**. The [restricted menu](boot-trial.md) has no ordinary
  restart or suspend action. A fresh 1.5-second Volume Down hold is
  available if touch fails before the request.
- **Paired installation candidate.** Use **Power → Return to Fastboot →
  Confirm Fastboot**. A failed preflight leaves the session running.
  The interface saves edits, stops Wi-Fi, closes the state volume and
  checks the request again before writing. The normal restart still
  requires a confirmed successful slot.

The manual paths also accept the known pending A record and the exact
one-try record observed on the second installed boot. This permits an
exit without changing [slot acknowledgment policy](slot-success.md).
The ordinary live RAM interface has no such writer. Check for outstanding
updates and recovery work before authorizing a test. An empty command
alone cannot establish that no update is pending.

## RAM observations

The first diagnostic required all zeroes. It refused the field, wrote
no command and returned to Android. The last session directly confirmed
the cleared first byte and exact remaining suffix. The first refusal
did not record the field contents.

| Revised RAM run | USB disconnect to Fastboot | Bootloader reason |
| --- | ---: | --- |
| 1 | 43.751 s | `bootonce-bootloader` |
| 2 | 43.746 s | `bootonce-bootloader` |

The second run started directly from the first Fastboot session. Its
kernel logged the consumed suffix at 26.070 s, verified the request at
26.071 s and restarted at 26.201 s. Both slots remained bootable and
successful with A active and retry counters A=2 and B=1. A normal
Fastboot reboot then reached stock Android with boot complete, 100%
charge and the bootloader still unlocked.

All three boots included the [stock FIPS test write](install.md#stock-driver-side-effects).
NixOS did not mount userdata, write `devinfo`, flash an OS or change
slots.

## Installed result

The touch confirmation in the boot-only trial triggered the one-byte
path. The service verified the request before restarting. The host
observed Fastboot after 46.459 seconds of USB absence, including the
time spent in the interface. The loader reported `bootonce-bootloader`.
This test covered one pending boot with Android userdata intact. The
paired installation's save and unmount path still needs hardware testing.
If entry fails, avoid repeated normal boots and use the hardware recovery
route.
