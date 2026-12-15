# Pixel 6 installation

The [combined installation](combined.md) targets one GB7N6 on
`CP1A.260305.018`. The [recovery requirements](../../docs/recovery.md)
still apply. The [stock rehearsal](inspection.md#targeted-stock-recovery-rehearsal-2026-12-13)
restored the signed boot image on A and reset Android userdata. It
started with stock Android and did not exercise a foreign filesystem.
A later [storage rehearsal](persistence.md) saved and restored a drawing
and ink across two RAM boots on the Pixel using ext4 on `userdata`.
The [live RAM image](live.md) remains separate.

## Installed layout

| Target | Intended contents | Size on this phone |
| --- | --- | --- |
| `boot_a` | Matching kernel, startup selector and NixOS stage 1 | 67,108,864 bytes |
| `userdata` | Private ext4 volume for local files and settings | 118,398,996,480 bytes |

The installation keeps the existing partition table, bootloader, radio,
vendor boot, verification metadata, Android system partitions, calibration
and slot B intact. Slot B is **not a backup**. Both slots share userdata.
There is no automatic slot switch or relock.

**Installing this pair destroys Android data.** The stock fstab
specifies F2FS with file encryption and [metadata encryption](https://source.android.com/docs/security/features/encryption/metadata).
The new volume is unencrypted. Anyone with the unlocked phone may
be able to read its files. Restoring Android can erase the NixOS volume.
Keep independent backups. Never boot stock Android expecting it to
preserve this volume. The stock fstab permits formatting userdata.

The [selector](entry.c) runs as `rdinit=/oriole-entry`. All NixOS
files live under `/oriole` in the generic archive. The stock vendor
`/init` and its module tree remain in place for the recovery branch.
Normal startup requires the paired identity, slot A, orange verified boot,
matching bootloader, a normal-boot marker and no conflicting mode.
It moves the RAM copy of the modules into the NixOS root and changes
root before starting the NixOS service. No Android process participates
in the NixOS session. This is a stage-1 system. It has no mutable
Nix store or general-purpose user account.

The [storage probe](storage-check.h) first checks the stock encryption
module parameters. It validates the UFS controller, partition names and
sizes before the [installed build](installed.h) opens userdata. The
service checks the filesystem ID and label, checks layout under a
read-only mount with journal loading disabled, then mounts ext4 with
device nodes, setuid and execution disabled. It never formats on failure.
The settings directory holds an [atomic snapshot](state.h) of the Sketch
canvas and ink. A successful save includes a readback check. The UI saves after 800 ms without touch events and before
display sleep or a requested restart. The files directory is reserved for
applications. There is no file manager yet. Wi-Fi passwords, stopwatch
state and in-progress touches stay in RAM. Pending edits can be lost on
power failure. The installed restart button requires confirmed slot
success. The [boot acknowledgment](slot-success.md) defaults to a
read-only plan. Only the opt-in installed build can set the success bit
in `devinfo` after health checks and a tap. A sector write could damage
adjacent factory data. The paired build uses the exact first-boot record and
checks the Fastboot return path before acknowledgment. A [separate acknowledgment trial](slot-success.md#boot-only-acknowledgment-trial)
used a boot image alone with Android userdata intact.

The separate **Return to Fastboot** confirmation can write a
[one-time command](fastboot-return.md) at the start of `misc` in
either installed variant. It never acknowledges a slot. Check for
pending update or recovery work before authorizing this operation.

## Stock driver side effects

The bootloader supplies the precise FIPS test range on this Pixel's
kernel command line. The [allowlist](storage-params.h) rejects missing,
duplicate or different values. Readback is required before loading the
controller. During normal initialization Google's [self-test](https://android.googlesource.com/kernel/google-modules/soc/gs/+/204078758737776959ecc85c527a00fd2cabb62f/drivers/ufs/ufs-pixel-fips.c#658)
writes a test pattern to the first 4 KiB block of the dedicated `fips`
partition and reads it back. A RAM boot of the storage probe or installed
build can cause this write even without mounting userdata. The diagnostic
is not a read-only disk experiment. Never substitute another range or
disable the test. See the [hardware log](inspection.md#storage-and-startup-checks-2026-12-13).

## Host build and checks

Work outside the repository with private files and restrictive permissions.
On ARM64 Linux use the pinned flake, Android image tools, e2fsprogs, LZ4,
cpio, Python 3.11 or newer, coreutils and QEMU. From the project root:

```sh
umask 077
nix build .#oriole-entry -o result-entry
nix build .#oriole-installed -o result-installed
nix build .#oriole-state-lab -o result-state
python3 devices/google-oriole/test_install.py
```

In an empty private directory, set `repo` to the repository root and
`drivers` to the [private GB7N6 input directory](wifi.md#host-build).
Use the [matching kernel and vendor archive](handoff.md#host-test-on-2026-12-12)
as `Image`, `kernel.lz4` and `vendor`. Keep the individually verified
USB identity in `device.private` with mode 0600. Never include that
file, either image, the profile or raw logs in the public tree.

```sh
umask 077
src="$repo/devices/google-oriole"
sh "$src/build-state.sh"
uuid=$(awk '/^Filesystem UUID:/ {print $3}' oriole-state/filesystem.txt)
mkdir candidate
python3 "$src/pack-installed.py" "$repo/result-entry/bin/oriole-entry" \
  "$repo/result-installed/initrd" "$drivers" device.private \
  candidate/initrd.lz4 --uuid "$uuid"
mkbootimg --header_version 4 --kernel kernel.lz4 --ramdisk candidate/initrd.lz4 \
  --cmdline rdinit=/oriole-entry --output candidate/boot.img
avbtool add_hash_footer --partition_size 67108864 --partition_name boot \
  --image candidate/boot.img --hash_algorithm sha256 --rollback_index 1772668800 \
  --salt 7925edd14ff9521304354b7f5776f440818564d1fb209662402cbac851badd81
avbtool verify_image --image candidate/boot.img
unpack_bootimg --boot_img candidate/boot.img --out candidate/unpacked
cmp kernel.lz4 candidate/unpacked/kernel
cmp candidate/initrd.lz4 candidate/unpacked/ramdisk
(cd candidate && sha256sum boot.img initrd.lz4 > SHA256SUMS)
sh "$src/check-state.sh" Image vendor "$repo/result-state/initrd"
sh "$src/check-installed.sh" "$PWD"
```

Each build creates a new UUID. The pair must stay together. The AVB
footer is unsigned and verifies internal consistency only. The unlocked bootloader accepted the
[boot-only trial](boot-trial.md). See the [combined hardware record](combined.md#installation-record-2026-12-13).
[The offline review](plan-install.py) uses a private reference JSON
containing `serial_digest` (SHA-256 of serial plus newline), `uuid`,
`boot_sha256`, `ramdisk_sha256` and `state_sha256`. The saved
`hardware.json` contains the device digest, capture time and a `values`
map of Fastboot readings. Use previously reviewed reference values,
not values regenerated from the input under review.

```sh
python3 "$src/plan-install.py" paired.json "$PWD" "$kit"
```

The review checks the saved hardware state, boot header and hashes,
[sparse image](https://android.googlesource.com/platform/system/core/+/refs/heads/main/libsparse/sparse_format.h)
geometry, ext4 identity, matching stock boot image, both firmware ZIPs
and platform tools. It cannot authorize writes or establish current device
state. The planner has no device access.

## Required before any new installation

- The [pending flag test](inspection.md#pending-slot-validation-2026-12-13)
  confirmed a three-try pending record. A RAM boot did not consume a try.
  The [boot-only trial](boot-trial.md) showed two tries on first boot
  and one after a missed Fastboot entry. A subsequent boot-only trial
  used the [new Fastboot request](fastboot-return.md) and preserved both
  remaining tries. The paired build syncs and unmounts persistent
  state before returning. The [slot A acknowledgment](slot-success.md)
  worked in the boot-only trial. The default package cannot mark A
  successful. Any new update to the paired installation requires
  a separate decision, recovery plan and Fastboot verification. Repeated
  failures could exhaust retries. Never rely on slot B.
- Verify a current off-device backup or document that the freshly checked
  phone has no personal data to back up. Confirm account access.
- Review the [targeted procedure](stock-recovery.md#targeted-stock-boot-restore-on-a)
  for the combined case of a stock boot restore and an ext4 volume.
  Replacing `boot_a` cleared its success flag in earlier trials. The
  storage-only test kept the signed boot image and its success flag.
  Do not assume Android can boot on foreign userdata to mark A successful.
  Review the
  [factory procedure](stock-recovery.md#factory-recovery-after-an-unlock)
  and rollback constraints before any restore. Google's factory script
  wipes data and also touches firmware and both slots.
- Require a separately reviewed writer with fresh device and image checks,
  a read-only plan and explicit owner authorization for destructive changes.
  Never install the live RAM build as a substitute.

## First installation results

The [combined installation](combined.md#installation-record-2026-12-13)
booted twice and restored Sketch and ink. Physical Recovery entry with
the selector, a combined stock restore, cold NixOS startup, charging,
low-battery shutdown and suspend with UFS active still need verification.
