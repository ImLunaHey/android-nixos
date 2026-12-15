# Pixel 6 installed boot with persistent storage

This procedure is for the inspected GB7N6 on CP1A.260305.018 only. The
[stock kit](stock-recovery.md) and [recovery requirements](../../docs/recovery.md)
apply. The two target partitions have been restored separately on this
device. **Recovery with both changed is untested.** This is a NixOS stage 1
system running the Google kernel. Android userspace stays out of a normal
NixOS session. Sketch and ink persist on an unencrypted volume. The rest
of the system runs from the initrd. Anyone with physical access may
read the files. Keep private data off this phone.

## Recovery plan for this pair

1. Stop before repeated boot attempts. For a responsive session with
   healthy wired power use Power → Return to Fastboot → Confirm Fastboot
   only with authorization for the one-time `misc` command. Otherwise
   use the [hardware entry procedure](stock-recovery.md) from power off.
   Do not select Start. Recovery must remain possible without NixOS.
2. Obtain specific restore and erase authorization. Restoring Android
   destroys the NixOS files. Verify the phone, USB path, firmware, battery,
   both slots, snapshot status and Google kit again. Stop on any mismatch.
3. Follow steps 1–3 of the [stock boot restore](stock-recovery.md#targeted-stock-boot-restore-on-a)
   with the matching **signed Google** boot image. Never flash the
   experimental image as a restore. Leave B, the partition table, radio
   and bootloader untouched. Do not relock.
4. Check the expected transition to A pending with three tries. **Go
   directly to Recovery mode** instead of starting Android with foreign
   userdata. At No command hold Power, tap Volume Up and release both.
   Check oriole and CP1A.260305.018. Select Wipe data/factory reset →
   Factory data reset. Only after Data wipe complete, reboot system now.
   See [Google's reset instructions](https://support.google.com/pixelphone/answer/16493042?hl=en).
5. Check Android Welcome, touch, Wi-Fi and physical Fastboot again.
   Confirm A is successful and both slots remain bootable. On any failure
   stop and review the verified stock kit. The full factory script needs
   separate approval and can affect firmware and both slots.

## Installation checks

Use the [opt-in build recipe](slot-success.md#offline-opt-in-build).
Bind a fresh volume UUID into the ramdisk and the whole boot image hash
into that volume. Verify the sparse geometry, kernel, payloads, archives
and device against the private reference. The [offline planner](plan-install.py)
does not access devices. Require a fresh hardware check and owner approval
for the destructive operations. Target only physical userdata, then
boot_a. Both Android data and any earlier NixOS files will be lost.

Check that A stays successful after the first write and becomes pending
with three tries after the second. The first boot must show two tries.
Save a disposable drawing, wait for the success message, then open System
and wait for at least 60 seconds uptime. The opt-in action checks the
exact first-boot record, the one-time Fastboot path, writable volume,
boot image digest and device health. With separate permission, tap
**Mark slot A successful** once. This requests a one-bit change in
`devinfo`. A sector fault could damage nearby factory data permanently.

After confirmed success use the one-time Fastboot request. Check A is
successful with two tries before rebooting NixOS normally. Confirm the
drawing, ink and slot on the second boot. Never repeat the acknowledgment.
Each boot runs the stock 4 KiB UFS self-test in `fips`. The later networking
build [verified wired charging](power.md#wired-charging-verified-on-2026-12-13).
Low-battery shutdown, suspend with storage mounted and cold boot still need
hardware verification. Keep sessions supervised and watch battery level.

## Installation record, 2026-12-13

The owner authorized replacing both partitions, leaving NixOS installed,
one first-boot acknowledgment and a confirmed Fastboot return. They
confirmed disposable or backed-up data, account access and no pending
update or recovery. No personal backup was made by the installer.
The Mac rechecked both Google archives, tools and signed stock image.
The [stock kit](stock-recovery.md) contains a copy of the restore procedure.

| Verified artifact | SHA-256 |
| --- | --- |
| Installed boot image | `1c1614a4767ab6c920748837d2201254b743882ca78836b90942fd31d4185902` |
| Generic ramdisk | `b9c03d32ab35b093dc5795e1dcfc897f113a87091c52f15bd88d173888f84904` |
| Initial sparse userdata | `2743592df1f3b829c0f3c7976fa66020aef90fe466d709c8ef3645474925a6f8` |
| Stock boot for recovery | `05c2fd51bc1472a77ac524b579c7e677e604d4cf1557f9dd8dec69034c9aa0ab` |

The offline run matched the Google kernel and packaged ramdisk, checked
ext4 before and after sparse conversion, simulated both boots in QEMU,
verified boot digest matching, simulated acknowledgment and Sketch reload,
rejected a wrong UUID and reached stock init on the recovery path.

Physical Fastboot reported Volume Down entry, 100% battery, A active
and successful with two tries, B successful with one try and no snapshot.
The host validated the private device identity, USB port, power, firmware,
partition types and sizes, image digests and sparse geometry. Platform
tools read super metadata and reported skipping a footer copy for the
sparse volume. Both approved writes succeeded.

| UTC | Operation | Fastboot result |
| --- | --- | --- |
| 02:15:34 | 220,411,588-byte sparse image to userdata | A still successful, two tries |
| 02:15:40 | 67,108,864-byte boot image to boot_a | A pending, three tries |
| 02:15:43 | Normal reboot | USB disconnected |

There was no RAM boot, slot selection, relock or host firmware write.
The signed Google boot image remains off-device. This procedure did
not exercise physical Recovery with the combined installation in place.

The owner reported **Drawing and ink saved**, **Slot A marked successful**
and Fastboot on the first boot. The same phone and port returned at
02:18:01 UTC after 136.994 seconds away from USB. Fastboot independently
reported `bootonce-bootloader`, active A successful with two tries and B
successful with one try. Both were bootable. Charge was 100% and there
was no pending snapshot. The one-write exception has been used.
At 02:18:09 UTC the Mac requested another normal boot from the unchanged
partitions. There was no intervening Android startup or restore.

On the second boot the owner confirmed **Slot A successful**, **Drawing
and ink restored** and the same drawing and ink in Sketch. The Pixel
was left running the installed NixOS interface. No second acknowledgment
or Fastboot return was requested. The second boot was verified on screen.
The live interface has no host USB control channel.

## Boot-only update

The [network update](network.md#boot-only-update-for-the-installed-system)
keeps this installation's original ext4 UUID, volume digest and Sketch
files. The original boot hash above remains the volume reference. Use the
separate network update record for the newer boot image. The stock
recovery plan and its limitations still apply.
