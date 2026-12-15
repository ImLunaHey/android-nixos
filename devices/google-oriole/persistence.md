# Pixel 6 RAM boot with persistent Sketch storage

This destructive rehearsal is specific to the inspected unlocked GB7N6
on CP1A.260305.018. Follow the [recovery requirements](../../docs/recovery.md)
and verify the [private Google kit](stock-recovery.md) first. A previous
stock reset and physical Fastboot entry worked. Recovery from this layout
must be checked separately. Keep the owner present at the buttons.

## Scope and stop conditions

- Pair the private `oriole-persistence-check` stage with the device and
  fresh volume using `pack-installed.py --persistence-check --uuid`.
  Keep the image in RAM. It must reject slot acknowledgment and boot trials.
- Verify the pinned kernel, ramdisk, device, USB port, firmware, slot flags,
  power and partition geometry. Validate the ext4 filesystem before and
  after sparse conversion. Exercise save, reload, interrupted save, mismatched
  UUID refusal and the stock init path offline.
- With explicit authorization and backups or disposable data, replace only
  existing physical `userdata` (118,398,996,480 bytes) once. This destroys
  Android data. Sparse writes do not securely erase every block.
  The new filesystem is unencrypted. Use only a disposable test drawing.
- Boot the same image twice from RAM without reflashing. Each UFS startup
  writes the stock 4 KiB self-test block in `fips`. Each confirmed
  [Fastboot return](fastboot-return.md) uses the command field in `misc`.
  No NixOS write to `devinfo`, boot image flash, slot change or relock.
  Check the save message and compare drawing and ink on the second boot.
  Stop on a mismatch. Keep physical Fastboot available and avoid Start.
- Leave Google's boot image in place. From hardware Fastboot choose
  **Recovery mode**. At **No command** hold Power, tap Volume Up and
  release both quickly. Check **oriole** and **CP1A.260305.018**.
  With explicit reset approval choose **Wipe data/factory reset** then
  **Factory data reset**. This erases the NixOS files. Only after
  **Data wipe complete** choose **Reboot system now**. Check Android
  Welcome, touch, Wi-Fi discovery and Fastboot slot flags. If Recovery
  fails, stop and review the stock kit before any further writes.

See [Google's reset instructions](https://support.google.com/pixelphone/answer/16493042?hl=en).
This isolates storage from the [paired installation](install.md).

## How the volume is checked

Use the [host build steps](install.md#host-build-and-checks) in a fresh
private directory, substituting `nix build .#oriole-persistence-check -o result-installed`
and passing `--persistence-check` to the packer alongside `--uuid`. The
paired installation planner describes different flash targets. Never
flash this RAM test boot image.

On this kernel the [SCSI disk driver](https://github.com/torvalds/linux/blob/v6.1/drivers/scsi/sd.c#L94)
reserves 16 minors per disk. The [partition code](https://github.com/torvalds/linux/blob/v6.1/block/partitions/core.c#L344-L350)
assigns later partitions a dynamic minor under [major 259](https://github.com/torvalds/linux/blob/v6.1/include/uapi/linux/major.h#L167).
Check the UFS controller path, disk, partition 27, name and sector count.
Read the kernel number and verify its reverse mapping through
`/sys/dev/block`. Check the opened block device again, including physical
identity, capacity and logical block size. Verify the paired UUID and
label before the initial read-only mount with journal replay disabled.
Only the expected layout qualifies for a writable mount.

[Sketch](state.h) saves the canvas and ink together in
`/oriole-state/settings/sketch.v1`. It syncs a temporary file, renames
it and syncs the directory. The rehearsal reads the file back and checks
its checksum and ink before reporting success. A confirmed return syncs
and unmounts storage before requesting Fastboot. The Nix store and other
session state stay in RAM. There is no general file manager or encryption.

## Pixel rehearsal on 2026-12-13

The owner confirmed disposable data, account access, no pending update or
recovery work, a destructive ext4 test and the final stock Recovery reset.
No personal backup was made here. Both Google archives, platform tools and
the signed stock boot image matched the [stock record](stock-recovery.md).
Android reported build 14887507, slot A, zero accounts, 100% and 32.1 °C.
Fastboot reported both slots successful and bootable with A active,
retries A 2 and B 1, no snapshot and an unlocked bootloader.

At 02:00 UTC the host read super metadata and sent a single 220,407,492-byte
sparse image to physical `userdata`. Platform tools reported a skipped AVB
footer copy for the sparse image and a successful userdata write. No other
Fastboot flash was issued. The first RAM boot showed **Mount blocked**.
It returned through the one-time command with unchanged slot flags. The
original code expected `8:27` before creating a block node. The emulator
used NVMe and had skipped that UFS-specific check.

The revised code checks the extended device number and its reverse mapping.
Tests now reject `8:27` and malformed numbers and exercise reverse mapping
in QEMU. The revised RAM image passed emulated save, interrupted temporary
file, reload, wrong UUID refusal, filesystem checks and stock init handoff.
The owner authorized two additional RAM sessions on the same volume.

| RAM boot | Screen reported by owner | USB absent | Fastboot return |
| --- | --- | ---: | --- |
| Initial | Mount blocked | 90.779 s | One-time command |
| Corrected, save | Drawing and ink saved | 49.495 s | One-time command |
| Corrected, reload | Drawing and ink restored, same drawing and ink in Sketch | 42.218 s | One-time command |

The Mac verified the same phone and port, `bootonce-bootloader`, A active,
both slots successful and bootable, retries A 2 and B 1, no pending snapshot
and 100% charge after each session. The last return was at 02:06:25 UTC.
The RAM builds use the stock 4 KiB UFS self-test and the one-time
`misc` request. The return path after a successful save requires a sync
and unmount. Evidence comes from the display and host Fastboot checks.
No drawing or personal data was copied to the host.

| Private artifact | SHA-256 |
| --- | --- |
| Original sparse userdata | `0224f8c762a34f283e3bb3a3ec2b07b2b9d4a5910b7dee7849b7ce0962d6fa78` |
| Initial RAM boot | `3353f3d66278dcc0171b31d5e1231c86c5f22aaad961ef591a66d1650d662853` |
| Both corrected RAM boots | `78c386554d20e7badcaf929eb02cb75d6ce5e0041c5eb500ceb1f28e23e0eae4` |
| Corrected initrd | `f9939477d2acb02ffe36307aabcb49c46bd57d7eaa2589fd5bd0469274741f99` |

This establishes Sketch persistence across a warm restart through Fastboot.
The two corrected sessions used identical boot images. Google’s boot image
remained on the phone. Neither a cold NixOS boot nor the combination of an
installed NixOS boot image with this volume was exercised.

## Stock reset after ext4

The Mac detected the same device in stock Recovery at 02:07 UTC.
The owner confirmed **Data wipe complete** and Android Welcome,
then verified touch and Wi-Fi discovery. The reset erased the test
volume contents. No network join or cellular test was requested.
The Mac saw the Android USB device again. A brief ADB connection closed
before a build query succeeded, so there is no post-reset Android shell
verification of the fingerprint or filesystem type.

The owner powered off and used Volume Down and Power. At 02:10:18 UTC,
Fastboot confirmed the same phone and USB port, `vol down pressed`,
100% at 4332 mV, unchanged bootloader and baseband, A active, both
slots successful and bootable, retries A 2 and B 1 and no pending
snapshot. The bootloader remained unlocked. The host requested a
normal reboot at 02:10:19 UTC.
The same phone returned in Android USB mode at 02:10:38 UTC.
The owner confirmed Android Welcome or setup again after that reboot.

The stock reset worked with the signed Google boot image and an
already successful slot A on this Pixel. Restoring both proposed
installation targets together remains untested. The approvals for this
single userdata flash, three RAM boots and reset have been used.
