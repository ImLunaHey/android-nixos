# Recovery to stock Android

Recoverability is a project requirement for both devices. The goal is to restore
a working stock Android installation even when the experimental NixOS system
cannot boot. Recovery must not depend on working NixOS, SSH or Android debugging.

The [Pixel 6 inspection](../devices/google-oriole/inspection.md) confirmed
physical Fastboot entry, USB communication and a normal return to Android.
The [Pixel 6 stock kit](../devices/google-oriole/stock-recovery.md) has verified
firmware archives and offline instructions for the inspected build.
The Pixel completed a same-build full OTA through intact stock recovery on
2026-12-12. A separate [targeted rehearsal](../devices/google-oriole/inspection.md#targeted-stock-recovery-rehearsal-2026-12-13)
on 2026-12-13 restored the original Google boot image to A and used
stock Recovery to reset Android data. The starting system was stock.
A later [installed trial](../devices/google-oriole/inspection.md#installed-boot-trial-2026-12-13)
returned to Android by restoring only Google's boot image with Android
userdata intact. One attempt to reach Fastboot instead started NixOS
again. The full factory script and recovery with both proposed partitions
replaced remain unverified. A subsequent
[one-time Fastboot request](../devices/google-oriole/fastboot-return.md)
worked twice from RAM on an already successful slot and once from a
[pending installed slot](../devices/google-oriole/inspection.md#installed-fastboot-return-2026-12-13)
with both remaining tries preserved. It requires a
separately authorized write to the command field in `misc`. Confirm
that no update or recovery operation is pending. Keep physical entry
available even when using this feature.
No software-only procedure guarantees recovery from all failures.

In the [Pixel userdata rehearsal](../devices/google-oriole/persistence.md)
Google’s boot image remained in place. After two NixOS RAM boots
shared an ext4 volume, stock Recovery wiped the test files and Android
reached Welcome. This route started with slot A already successful.

## Power before device work

Use 80% as this project's minimum starting charge for flashing, restoration or
experimental boot sessions; aim for 100% for the first session. This is a
conservative project margin, not a manufacturer-specified flashing threshold.
Google recommends at least 70% for a Pixel factory reset:
[Pixel reset preparation](https://support.google.com/pixelphone/answer/4596836).

Keep the host computer on reliable power, use a reliable USB data cable and
prevent host sleep during transfers. Do not assume an experimental kernel
charges the battery merely because USB is connected. Keep early boot tests
short until charging and battery reporting are verified. Below 50%, finish any
active write normally, then pause further tests and recharge through a known
working charging mode. Never interrupt a flash to meet this threshold.

## Before experimental flashing

Prepare a separate recovery record for each physical phone:

1. Record the exact model, installed build, bootloader revision, lock state and
   relevant rollback restrictions. Record slot state where applicable.
2. Save compatible stock firmware and its provenance/checksums on another
   computer. A local checksum detects later corruption; verify published hashes
   or signatures where available to establish provenance too. Do not assume an
   older stock image will still be accepted after firmware updates.
3. Back up personal data off-device before any unlock or restore operation.
   Record device-unique partitions such as Samsung EFS and calibration storage;
   preserve them and, where a validated read method exists, back them up privately.
   Do not unlock/root a phone merely to satisfy a backup checkbox without first
   addressing the resulting wipe and irreversible changes.
4. Verify the physical-button route into the manufacturer's bootloader/download
   mode and host USB detection, independently of a working OS. Record exact
   instructions and tool versions for that model on the available host computer.
5. Document the exact stock restore procedure and expected partitions. Rehearse
   it with the owner's authorization, confirm Android boots and basic hardware
   works, and record the firmware hashes and outcome. Until then, mark recovery
   unverified and do not proceed to experimental flashing.

Keep recovery firmware, partition dumps and identifiers outside the public
repository. Publish only instructions and redacted verification results.

## Experimental boot and storage design

- Retain the manufacturer's bootloaders, partition tables and hardware recovery
  entry paths. Do not use repartition/PIT replacement, bootloader replacement or
  firmware downgrade as part of the NixOS installation path.
- Keep modem firmware, identity data and calibration partitions out of all
  experimental write targets. Avoid changes to rollback counters and bootloader
  security state beyond a separately reviewed unlock procedure.
- Prefer a verified temporary boot with an initramfs and RAM-backed filesystem
  for the first shell. Do not mount internal storage writable during that stage.
  A temporary boot is not a guarantee: buggy code still has hardware access and
  a custom boot may have irreversible security-state consequences.
- If temporary boot is unavailable, first document the smallest required set of
  writes and how each will be restored. Preserve the recovery mechanism needed
  to reverse those writes. Do not infer Samsung behavior from Pixel fastboot.
- Plan persistent NixOS storage only after the recovery baseline is demonstrated;
  use an explicitly selected existing partition or verified external-storage
  method without changing the partition table. Document any Android data loss.
- Treat factory restoration separately from experimental installation. A vendor
  restore may legitimately update firmware; review its rollback and slot effects
  rather than applying experimental write rules blindly to a vendor script.
- Leave bootloaders unlocked during development. Relocking is a separate final
  stock-restoration operation, considered only after compatible stock images are
  restored and verified under the manufacturer's instructions.

## Future flashing tooling

Image builds and Nix evaluation must never trigger device writes. A future flash
tool must require explicit device selection, verify model/identity and recovery
readiness, check image hashes and partition sizes, and show the intended writes
before executing them. Use per-device partition allowlists, not arbitrary raw
disk targets. Abort on unknown or mismatched state. Never automate relocking.

The [Pixel offline planner](../devices/google-oriole/plan-install.py)
checks a recorded snapshot and the private installation pair. No host
installer exists. The [Pixel slot A success bit](../devices/google-oriole/slot-success.md)
shares storage with potential factory identifiers. The owner separately
authorized one success-bit write in the [initial trial](../devices/google-oriole/inspection.md#installed-boot-acknowledgment-2026-12-13)
and one on the first of [two consecutive boots](../devices/google-oriole/inspection.md#consecutive-installed-boots-2026-12-13).
Fastboot confirmed success with two tries left after each of those
consecutive boots. The [combined installation](../devices/google-oriole/combined.md)
had a separate one-write exception and one authorized Fastboot return.
Fastboot confirmed success before the second installed boot. These
exceptions are spent. The [network update](../devices/google-oriole/network.md)
had a separate one-write exception for A and one Fastboot request. Both
were used and Fastboot verified successful A with two tries left before
the next boot. The [permanent stage 2 installation](../devices/google-oriole/permanent.md#signed-switch-candidate-on-2026-12-13)
had its own one-bit success exception and Fastboot request. Both were used.
Fastboot confirmed A successful with two tries before the second boot.
Further slot writes or Fastboot requests need separate authorization. Restoring
Android may not repair damage to neighboring data.
The [installation notes](../devices/google-oriole/install.md)
cover the separate stock UFS driver's FIPS self-test write during startup.

## Pixel 6 specifics

Use Google's `oriole` factory firmware and account for anti-rollback restrictions.
Google specifically documents a Pixel 6 bootloader rollback change in May 2025
and a failure mode where an incompatible inactive-slot bootloader prevents
fallback. Therefore an untouched second slot is not automatically a safe backup.
Inspect both slots and follow Google's applicable preparation instructions before
experimenting; do not blindly switch slots or downgrade firmware.

Factory images can restore stock software but erase user data. A full OTA may
be useful when stock recovery remains available; it is not the sole recovery
strategy for a device whose recovery/boot images have been replaced.

Source: [Google factory images and slot warnings](https://developers.google.com/android/images).

## Galaxy S10+ SM-G975F specifics

The [15 December 2026 stock rehearsal](../devices/samsung-beyond2lte/stock-recovery.md)
passed on this Mac: physical Download Mode entry and host communication,
ten explicit same-build stock OS partitions restored, then Android startup,
Settings, nearby Wi-Fi discovery and camera preview confirmed. Manufacturer
bootloaders, modem, PIT and identity/calibration partitions were preserved.
Android still reports locked/green and warranty bit zero. No deliberate
userdata wipe was performed. Recovery from NixOS or changed userdata remains
untested, and the private rehearsal wrapper uses Android for preparatory
checks. An OS-independent readiness procedure is still required for emergency
recovery. Download Mode reported `KG: Prenormal`; custom boot work is gated
on resolving that state and separately authorizing any unlock or fuse change.

Prepare a stock restore through Samsung Download Mode using firmware for
SM-G975F, the appropriate regional/carrier configuration and an accepted
bootloader revision. Validate the restore tool on the available host; neither
Pixel fastboot commands nor tools merely being installed establish support.
Do not use repartitioning, PIT replacement or EFS erasure as troubleshooting steps.

Booting an unofficial kernel can permanently trip the Knox warranty bit. Stock
Android restoration does not reset that hardware fuse; Samsung Pay, Secure
Folder and other Knox-dependent services may remain unavailable. If retaining
those services is required, this device cannot be treated as a reversible native
NixOS experiment. Disclose and resolve that limitation before a custom boot.

Sources: [Samsung Knox FAQ](https://docs.samsungknox.com/admin/knox-platform-for-enterprise/faq/),
[Samsung's explanation of the irreversible bit](https://docs.samsungknox.com/admin/fundamentals/kbas/kba-360039680233/).
