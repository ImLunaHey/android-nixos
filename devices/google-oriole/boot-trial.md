# Pixel 6 installed boot trial

**[Hardware result](inspection.md#installed-boot-trial-2026-12-13).**
NixOS started from storage twice. The first exit missed Fastboot
and consumed another retry. The second reached Fastboot with one try
left. Stock restoration succeeded. The revised
[one-time Fastboot request](fastboot-return.md) passed two RAM tests.
A [second installed trial](inspection.md#installed-fastboot-return-2026-12-13)
then reached Fastboot by touch on the first attempt with two tries left.
The host restored the signed Google image and confirmed A successful.

This experiment isolates the first normal boot from the
[paired installation](install.md). Only `boot_a` is replaced, temporarily.
The selector, stock kernel, private touchscreen driver, NixOS stage 1
and systemd service start from the installed image. Android userdata
stays in place. Sketch and settings are volatile in this build.

The ordinary [trial](trial.h) loads UFS with the checked factory parameters,
including its [4 KiB self-test write](install.md#stock-driver-side-effects).
It opens the slot record read-only and applies the same [policy](slot-plan.h)
as the installed system. The home screen shows **Slot A pending / 2 tries**
only when the complete record passes. The trial excludes the userdata
mount, slot writer and persistence service. It restricts the interface
to local apps and a Power menu with only a one-time Fastboot action.
The [acknowledgment trial](slot-success.md#boot-only-acknowledgment-trial)
is a separate opt-in package with additional checks and write risks.

## Offline build

Use the private inputs from the [installation recipe](install.md#host-build-and-checks).
Build `nix build .#oriole-boot-trial -o result-trial` and `nix build .#oriole-entry -o result-entry`
on ARM64 Linux. Use an empty private directory with a `candidate` subdirectory.

```sh
umask 077
python3 "$src/pack-installed.py" "$repo/result-entry/bin/oriole-entry" \
  "$repo/result-trial/initrd" "$drivers" device.private \
  candidate/initrd.lz4 --boot-trial
```

Use the same header v4, kernel, `rdinit=/oriole-entry`, partition size
and AVB parameters as the paired build. Do not create or flash a data
image. Check both unpacked payloads, exact device identity and hashes.
QEMU uses the matching vendor ramdisk and a synthetic pending record.
The normal route must reach the systemd service, check the files and
restart. With `oriole.lab=recovery` the stock vendor init should start
without the NixOS service. QEMU cannot test the physical recovery menu.

## Boundaries for a supervised trial

Follow the [recovery rules](../../docs/recovery.md). A trial requires
explicit authorization for the test image, the UFS self-test, the
one-time command in `misc` and stock restoration. Confirm no update
or recovery operation is pending.
Keep the verified signed stock boot image and Fastboot available on
the host before starting. With a pending slot every normal attempt
can spend a retry. Do not use repeated normal boots to troubleshoot.

On the first normal boot verify **Slot A pending / 2 tries** and wait
for the mint Power dot after provider and watchdog checks. Use **Power →
Return to Fastboot → Confirm Fastboot** once. Leave the physical keys
alone so the bootloader entry reason can be attributed to the command.
Check for `enter-reason: bootonce-bootloader` and two tries remaining.

If touch fails before confirmation, a fresh 1.5-second Volume Down hold
can trigger the same request. Keep holding until Fastboot appears for
physical entry. Stop on an unexpected slot record, an unplanned second
boot or a blocked or uncertain request. A [planned second boot](slot-success.md#checking-a-second-consecutive-boot)
requires a confirmed successful slot and separate authorization.
Do not repeat a failed exit. Review the
[hardware recovery route](stock-recovery.md) before proceeding.
The normal restart menu is unavailable. The fault handler requests
power off, which cannot guarantee the phone stays off on USB.

Leave Fastboot at its menu. Inspect identity, firmware, bootability,
tries, update status, battery and geometry again. Restore only the
[verified stock boot image on A](stock-recovery.md#targeted-stock-boot-restore-on-a)
under the agreed recovery plan. Confirm Android startup and the A
success flag. No wipe or slot switch is part of this test.
