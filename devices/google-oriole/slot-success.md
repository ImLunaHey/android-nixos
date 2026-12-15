# Acknowledging a healthy Pixel 6 boot

The [stock rehearsal](inspection.md#targeted-stock-recovery-rehearsal-2026-12-13)
showed why this matters. Restoring even the original signed `boot_a`
cleared its success flag and gave A three tries. Android acknowledged
the next boot. An installed NixOS system must handle the pending flag
before more restarts consume those tries. [Android documents the retry
rules](https://source.android.com/docs/core/architecture/bootloader/updating).
Never depend on slot B for recovery.

## Scope and risk

The owner approved code and offline testing for **one bit** on the paired
GB7N6 with CP1A.260305.018. Separate authorizations covered one write
in the initial trial and one on the first of two consecutive boots.
A separate [combined installation](combined.md) received its own
one-write approval. No approval carries forward to a new installation.
The ordinary installed build reads the record and shows a plan. Live RAM
builds have no acknowledgment path. The separate `oriole-slot-check`
diagnostic reads metadata and restarts. Loading UFS also triggers
[the stock FIPS write](install.md#stock-driver-side-effects).

The [hardware diagnostic](inspection.md#slot-metadata-diagnostic-2026-12-13)
matched Google's [Pixel slot layout](https://android.googlesource.com/device/google/gs-common/+/755a64eca6e84e1dbcf9bc5b79d4e5e20ec6d331/bootctrl/aidl/DevInfo.h)
and [boot control implementation](https://android.googlesource.com/device/google/gs-common/+/755a64eca6e84e1dbcf9bc5b79d4e5e20ec6d331/bootctrl/aidl/BootControl.cpp#403).
This port does not implement Google's alternative GPT path or call its
separate anti-rollback operation. The firmware recognized the flag on a
restart to Fastboot and on the next normal NixOS boot.

`devinfo` can also hold [factory identifiers on Tensor Pixels](https://github.com/nullbytepl/pixel-devinfo-parser).
The [writer](slot-write.h) permits only `sdd1` on the verified UFS
controller, device 8:49, 8,192 bytes with 4,096-byte logical blocks.
It requests one byte at offset 49 with mask `0x02` set, leaving all other
bits intact. The storage stack can rewrite an entire sector. Power loss
or a controller fault could corrupt neighboring factory data. Reinstalling
Android may not repair that damage. No other identity or calibration
operation is permitted.

## Pending state observed on the Pixel

The [stock-only test](inspection.md#pending-slot-validation-2026-12-13)
found A pending with flags `0x0c` and three tries, B successful with flags
`0x0a` and one try, and zero reserved bytes. The RAM boot consumed no try.
The [planner](slot-plan.h) correctly blocked this record. Android then
booted normally and Fastboot confirmed A successful with two tries.
The [installed trial](inspection.md#installed-boot-trial-2026-12-13)
showed the two-try pending state on the first normal boot. A missed
Fastboot entry consumed another try and the next session correctly
blocked the one-try record. Neither session wrote the success flag.
The [one-time Fastboot request](fastboot-return.md) later worked twice
from RAM with A already successful. In the [second installed trial](inspection.md#installed-fastboot-return-2026-12-13),
Fastboot reported A pending with the same two tries NixOS read before
the restart. A [later acknowledgment trial](inspection.md#installed-boot-acknowledgment-2026-12-13)
set the bit and returned to Fastboot. Fastboot reported A successful
with two tries before stock restoration. In a [separate two-boot test](inspection.md#consecutive-installed-boots-2026-12-13),
the next normal NixOS boot inherited success with the same two tries.
A cold power cycle remains untested.

## Boot-only acknowledgment trial

The dedicated `oriole-ack-trial` build uses the installed
[trial selector and restricted Power menu](boot-trial.md). It omits
the userdata mount and normal restart action. The other boot-only
builds have no acknowledgment writer. Never boot this image from RAM.

Before offering a write, the trial requires the exact two-try record
with flags `0x0c`, a read-only [Fastboot request check](fastboot-return.md),
healthy wired power and the System page after 60 seconds of awake
uptime and 30 seconds of watchdog monitoring. The tap repeats the
checks and allows one attempt. The expected flags become `0x0e`.
On verified readback the Fastboot action requires that new state.
If the result is uncertain, stop. Do not retry or select a normal boot.
Keep the physical Fastboot route available.

This variant binds its running ramdisk to the boot partition without
needing a data volume. The private packer includes a fresh 32-byte
random value as 64 lowercase hex digits and a newline. The offline
[packing step](seal-trial.py) hashes the 64 digits followed by the
entire 64 MiB image with a zeroed checksum field. The 64 ASCII digits
of the SHA-256 result occupy previously empty padding immediately
before the 64-byte AVB footer, outside the boot payload and vbmeta.
The running service verifies the same calculation twice, using the
value read from its own ramdisk. The host verifies the final image's
independent SHA-256 before flashing. This detects accidental mismatches
and provides no signature or protection against a malicious image.

For an offline build follow the [boot-only recipe](boot-trial.md#offline-build)
with `nix build .#oriole-ack-trial -o result-trial`. In a fresh private
directory run `python3 -c 'import secrets; print(secrets.token_hex(32))' > nonce`
with `umask 077`. Replace `--boot-trial` with `--ack-trial nonce` and
build the usual header v4 and AVB footer into `before-seal.img`. Then run
`python3 "$src/seal-trial.py" before-seal.img nonce candidate/boot.img`.
Verify AVB again, unpack and compare both payloads, hash the final
image, and test both QEMU startup paths. The emulator checks the nonce
file and synthetic pending record. Host tests exercise the checksum,
the one-bit operation on disposable files and the failure cases.

## Checking a second consecutive boot

The first Fastboot inspection tests whether the loader recognized the
acknowledgment. A second normal boot tests whether Linux starts again
without spending a retry or requesting another acknowledgment. This
requires separate authorization for the two boots and their writes.

1. Check that the first return reports `bootonce-bootloader`, A active
   and successful with two tries, B successful with one try, both
   bootable and no pending snapshot. Repeat the device and power checks.
2. Start the same installed image directly from Fastboot. Keep the first
   flash in place. A reflash would invalidate the test by clearing the
   success bit. An Android startup could set it independently.
3. Look for **Slot A successful** on Home and **Slot A already marked
   successful** in System. Do not tap a write button on the second boot.
   Stop if the status differs. Use the supervised one-time Fastboot
   return after startup checks, and compare the flags and retry counts
   before restoring stock.
4. After the authorized restore, check the previous kernel console for
   the slot record at startup and any acknowledgment event. A second
   NixOS session can replace the first console, so save each Fastboot
   observation on the host as it happens.

## Paired installation protocol

1. The installed selector checks normal startup on A, private device
   identity, bootloader and unlocked verified-boot state. The UI checks
   the paired ext4 volume and snapshots the slot record read-only.
2. The [planner](slot-plan.h) requires version 3.15, zero reserved slot
   bytes, two tries on active bootable A and the observed inactive B
   (one try, flags `0x0a`). A's `fastboot_ok` bit is preserved. Success
   already set is a no-op. For pending A the model accepts `0x0c` or
   `0x04` with two tries. The latter allows for stock initialization
   clearing `fastboot_ok`. The paired writer additionally requires the exact
   observed pending record with `0x0c` and a successful read-only check of
   the one-time Fastboot request before offering or committing a write.
3. For a pending boot, open **System** and keep the screen awake.
   Wait for 60 seconds of awake uptime and at least 30 seconds since
   watchdog heartbeats began. The UI requires working touch and display,
   the wake key, wired power, healthy battery readings at 80% or higher,
   no pending edits or shutdown, and successful sync on writable storage.
   The default build stops at **Read-only plan**.
4. Only the opt-in build checks the SHA-256 of all 64 MiB of `boot_a`
   against the private volume and offers **Mark slot A successful**.
   A tap repeats the checks and authorizes one attempt in that session.
   The writer opens the partition exclusively, compares fresh metadata
   with the startup snapshot, writes synchronously, syncs and verifies
   the record twice including a reopen. It never resets retries, switches
   slots or retries an uncertain write. Readback cannot prove durability
   across a real power cycle.
5. The normal restart button requires confirmed success. If blocked or
   uncertain, avoid further normal boots. Use the hardware Fastboot
   route and inspect slot flags before deciding how to recover.

The digest detects mismatches with the paired disk. It is stored on
unencrypted storage and is not a signature or proof of how the running
kernel was launched. Never RAM-boot the installed image. Use a fresh UUID
per pair and keep the [independent offline review](install.md#host-build-and-checks).

## Offline opt-in build

Use the [host recipe](install.md#host-build-and-checks) in a fresh private
directory with these changes. No build command communicates with a phone.

- Build `nix build .#oriole-installed-ack -o result-installed` in the
  repository. The packer requires `--allow-slot-success` for this variant
  and rejects that option for the default build.
- Before packing, run `uuid=$(cat /proc/sys/kernel/random/uuid)` on Linux.
  Defer volume creation until the candidate and checksums exist.
- After verifying the boot image and generating `candidate/SHA256SUMS`,
  run `sh "$src/build-state.sh" --bind-boot "$uuid"` on Linux with
  diffutils available. This embeds a root-owned boot digest in the
  paired ext4 image. Run `sh "$src/check-installed.sh" "$PWD"`.

The emulator supplies the boot image as a regular file on a disposable
volume and checks its digest. A synthetic 8 KiB record exercises planning,
one-bit update, readback and a second boot with a read-only descriptor.
All bytes are compared, including opaque filler. The test also checks
Sketch persistence, wrong-volume rejection and the recovery handoff.
QEMU cannot validate the Pixel storage controller, bootloader acceptance
or restoration from an installed NixOS volume. **Do not flash.**
