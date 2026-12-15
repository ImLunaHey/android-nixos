# Pixel 6 stock recovery kit · CP1A.260305.018

Prepared 2026-12-12 for a Google Pixel 6 (`oriole`, GB7N6) running Android 16,
build 14887507, patch 2026-03-05. Both archives passed Google's SHA-256
checks. **The locked full OTA rehearsal succeeded on 2026-12-12.** Stock
recovery returned status 0. Android booted twice on A with green verified
boot. Fastboot marked both slots bootable and successful. B was not retested
after the OTA. On 2026-12-13 a targeted restore of Google's boot image
to A and a stock recovery reset returned the Pixel to Android Welcome.
This started on Android. The [boot-only NixOS trial](inspection.md#installed-boot-trial-2026-12-13)
was subsequently reversed by restoring the signed boot image with
Android userdata intact. A separate test replaced only userdata with
ext4 and returned to Android Welcome through a stock reset. Recovery
after replacing both targets and the full factory script remain untested.
Do not switch slots.

The private kit lives in
`~/Library/Application Support/android-nixos/recovery/oriole/CP1A.260305.018/`
on the Mac. Keep the entire directory together, including the offline copy of
this guide. The kit contains stock software. Back up personal data separately.

For a [userdata-only test](persistence.md) with the original Google boot
image and successful A flag intact, use the stock reset directly from
hardware Fastboot after the checks below. Skip the boot image write.
Never start Android expecting it to preserve the NixOS files.

For the [combined installation](combined.md#recovery-plan-for-this-pair)
restore the matching stock boot image first and go directly to stock
Recovery for the authorized reset. This sequence remains untested.
The private kit has a standalone copy in `combined-procedure-2026-12-13.md`.

## Check files without touching the phone

Open `Verify.command` from Finder or run it in Terminal from the kit directory.
It checks the manifests, tools and both archives locally. Stop on any failure.
If that script is unavailable, run `shasum -a 256 -c SHA256SUMS` and
`shasum -a 256 -c TOOLS.sha256` from the kit directory. Compare the firmware
hashes with Google's exact March 2026 row for `CP1A.260305.018` (no suffix).

| Google source | File | Published SHA-256 |
| --- | --- | --- |
| [Full OTA](https://developers.google.com/android/ota#oriole) | `oriole-ota-cp1a.260305.018-cb171119.zip` | `cb17111914619452c0a753824938b52efaa8cf7026006027838fe5ccf0aebe12` |
| [Factory image](https://developers.google.com/android/images#oriole) | `oriole-cp1a.260305.018-factory-9f6e0373.zip` | `9f6e03733e585d43153d4e02e27588c2666bee4db4b9f33d5d67e6617b885389` |

The [Google SDK index](https://dl.google.com/android/repository/repository2-3.xml)
listed `platform-tools_r37.0.4-darwin.zip` with SHA-1
`d3a7b6bec229a1f6d4a820ca5b22eefbafdeb08f`. The downloaded archive matched.
`platform-tools/` contains that release. The Mac ran both version commands
and detected the phone in Android with this ADB. `platform-tools-36.0.2/`
preserves the earlier local tools used during physical Fastboot inspection.
`TOOLS.sha256` records local hashes for both. Check Google's
[current tools](https://developer.android.com/tools/releases/platform-tools)
before a future restore.

## Decide whether this kit still applies

1. Check the model and installed build again. The OTA metadata matched
   `google/oriole/oriole:16/CP1A.260305.018/14887507:user/release-keys`
   and timestamp `1771034200`. The factory package requires bootloader
   `slider-16.4-14548185` and radio `g5123b-145971-260109-B-14688209`.
   Both matched the running phone. After an update, obtain compatible
   firmware and verify it again. Never downgrade to force a match.
2. Check for pending system updates before planning a reinstall. Stop if
   compatibility, update state, rollback restrictions or device identity are
   unclear. Google documents a Pixel 6 bootloader rollback change in May 2025
   and an incompatible fallback risk. The inactive bootloader version remains
   unknown. A successful flag alone cannot establish that B will boot.
3. Confirm an independent data backup and account access. Charge to at least
   80%, use reliable host power and a direct data cable, and disconnect other
   Android devices. Keep the Mac awake. Reserve extra working space before
   extracting anything. The outer factory ZIP expands to 3,592,881,875 bytes
   and Fastboot may require additional temporary space.
4. From power off, hold Volume Down and Power until Fastboot Mode appears.
   Release both. This worked on the inspected phone. To check the connection
   from the kit folder, use `./platform-tools/fastboot devices` and
   `./platform-tools/fastboot getvar product`. Expect one device and
   `oriole`. Record current-slot, version-bootloader, unlocked, and both
   slots' successful and unbootable flags again. Choose **Start** to return
   to Android without beginning a restore.

## Restore procedures for a separately authorized session

**Stop before applying an update, unlocking or flashing.** These instructions
are for a future recovery session. File verification does not grant permission
to write to the phone.

### Stock recovery available, including a locked bootloader

Google's [full OTA procedure](https://developers.google.com/android/ota#instructions)
normally preserves user data and works with a locked bootloader. Stock recovery
must accept the signed package. During the rehearsal, authorized Android ADB
used `adb reboot sideload` to enter sideload mode directly. The manual entry
route below is for recovery without a working Android session.

1. In Fastboot Mode, use the volume keys to highlight **Recovery mode** and
   Power to select it. At **No command**, hold Power, tap Volume Up and
   release both. Avoid the wipe option.
2. Select **Apply update from ADB**. In the kit folder, run
   `./platform-tools/adb devices`. Proceed only with one expected device in
   `sideload` state. Use the complete, verified OTA ZIP, still compressed.
3. Once authorized, the update command from the kit folder is
   `./platform-tools/adb sideload oriole-ota-cp1a.260305.018-cb171119.zip`.
   Wait for the phone's final result. On rejection, record the error and stop.
   Never force a downgrade, switch slots manually or escalate to a wipe.
4. After success, select **Reboot system now** and perform the checks below.
   The rehearsal moved the active slot from B to A. Recheck the actual
   state after each install.

### Targeted stock boot restore on A

This route is specific to the inspected unlocked oriole, still on the
same firmware and slot A. It assumes intact Google system, vendor,
verification and recovery components. Stop on any mismatch. A factory
reset erases local files, apps and settings. Confirm separate authorization
for each destructive operation, backup status and account access first.

1. Complete the checks above. Enter hardware Fastboot and confirm one
   matching serial and USB port, bootloader Fastboot, current slot A,
   both slots' bootability, success flags and retry counts, no pending
   snapshot, matching radio and bootloader, sufficient battery and an
   unlocked device. Record the values privately. Never select another slot.
2. Read only `boot.img` from the factory archive's nested
   `image-oriole-cp1a.260305.018.zip`. Keep it in a separate private
   directory. Verify SHA-256
   `05c2fd51bc1472a77ac524b579c7e677e604d4cf1557f9dd8dec69034c9aa0ab`,
   a 67,108,864 byte file and matching partition size, boot header v4,
   zero generic ramdisk and a valid signed AVB footer. Confirm the
   fingerprint and rollback index 1772668800. A candidate image may
   have the same filename and size.
3. Review the plan. The only host write is the verified Google image
   to `boot_a`. With authorization, repeat all target checks immediately
   before using the verified Fastboot tool with the explicit serial and
   `flash boot_a` followed by the absolute stock image path. Save the
   result and re-read the slot flags. On failure, stop in Fastboot.
4. On this Pixel, writing A cleared its success flag and set its retry
   count to three. This is [documented slot behavior](https://source.android.com/docs/core/architecture/bootloader/updating).
   When userdata is still Android's, boot Android and check that A becomes
   successful again before a separately approved reset. If userdata has
   been replaced, this sequence is **untested**. Do not rely on Android
   accepting the foreign volume or on fallback to B.
5. With reset authorization, use [Google's hardware reset instructions](https://support.google.com/pixelphone/answer/16493042?hl=en)
   from Fastboot. Choose **Recovery mode**, open the menu at **No command**
   with Power and Volume Up and confirm the build. Select **Wipe data/factory
   reset**, then **Factory data reset**. Wait for **Data wipe complete**
   before choosing **Reboot system now**. Verify startup and both slots.

This procedure does not run the full factory script below. The phone's
own recovery manages data erasure and formatting.

### Factory recovery after an unlock

**This route wipes data.** The factory archive cannot be flashed directly
through the locked bootloader. Unlocking also wipes data and may be unavailable.
Do not rely on unlocking a nonbooting phone. If stock recovery is unavailable
and the bootloader is locked, stop and review Google's support options.

1. With separate authorization, verify unlock eligibility and the actual lock
   state against [Google's factory instructions](https://developers.google.com/android/images#instructions).
   Resolve any required unlock separately. Never relock during development.
2. Extract only the outer factory ZIP into an empty directory with sufficient
   space. Leave the inner image ZIP intact. In the extracted
   `oriole-cp1a.260305.018` directory, review Google's `flash-all.sh`.
   Put the verified platform tools first on PATH using a path without spaces
   because the script expands the Fastboot path unquoted. Verify
   `which fastboot`, `fastboot --version` and the single target again.
3. Google's script writes the bootloader and radio, rebooting into Fastboot
   after each, then runs a wiping OS update. The inner manifest covers boot,
   dtbo, pvmfw, vendor_boot, vbmeta, vbmeta_system and vbmeta_vendor. It
   requests userspace Fastboot, a super update, system, system_ext, product,
   vendor, vendor_dlkm, the other slot's system image, and userdata and
   metadata erasure. This affects both slots. Review the full scope before
   authorizing the script. These are vendor restore operations only.
4. Only for an authorized factory restore on the confirmed unlocked device,
   run Google's unmodified `./flash-all.sh` from that extracted directory.
   Keep the connection intact through every reboot. Check all output for
   failures. If any step fails, preserve the log and stop before further work.

## Evidence after a restore

Confirm Android finishes booting, the expected build and radio are present,
and charging, USB, Wi-Fi and cellular service work. Check verified boot against
the actual lock state. Return to hardware Fastboot and recheck both slots.
Record the package hash, tool versions, route used and outcome privately.
A successful OTA alone does not demonstrate the factory restore path.
Consider relocking only as a separate decision after fully verifying stock
software under Google's guidance.
