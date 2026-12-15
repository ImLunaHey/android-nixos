# Stock recovery rehearsal for SM-G975F

A same-build stock OS restore passed on the inspected S10+ on 15 December
2026. Android startup and basic hardware checks passed afterward. Recovery
from a native NixOS installation or changed userdata remains untested.
Follow the [project recovery requirements](../../docs/recovery.md).

## Device and authorization

Target the inspected `SM-G975F`, Exynos 9820, with Android 12 build
`SP1A.210812.016.G975FXXSGHWC2`. Android reports bootloader and baseband
`G975FXXSGHWC2`, CSC `G975FOVFGHVK1`, sales/carrier code `VOD`, and country
`UK` / `GB`. The bootloader reports locked through Android properties,
verified boot is green, and the warranty property is zero. Independently
confirmed Download Mode observations are recorded below.

The owner declared all phone data disposable and reported no signed-in
Google or Samsung accounts. No personal backup was taken. The available
restore host is this Mac. The owner authorized proceeding with stock
recovery preparation and rehearsal; this does not authorize a custom image,
bootloader unlock, firmware downgrade or Knox fuse change.

The damaged display is visible and touch mostly works. Hardware-button
Download Mode entry and readable status have been demonstrated on this phone.

## Download Mode observations

The owner could not use the damaged top touchscreen to power off, so the
host issued a normal `adb shell reboot -p` after checking the exact model
and installed bootloader. The owner then entered Download Mode with the
physical Volume Down/Bixby/USB sequence and supplied a readable screen photo.
The photo is not included here because it also contains unique identifiers.

| Field | Download Mode screen |
| --- | --- |
| Product | `SM-G975F` |
| Current binary | `Samsung Official` |
| KG state | `Prenormal` |
| FRP lock | `OFF` |
| OEM lock | `ON(L)` |
| Secure Download | `Enabled` |
| Carrier | `VOD` |
| Warranty void | `0 (0x0000)` |
| RP SWREV | `B:16 K:16 S:16` |

The host detected USB `04e8:685d` on the same physical port. The Download
Mode protocol independently reported `SM-G975F`, bootloader `G975FXXSGHWC2`
and sales code `VOD`. The read-only PIT operation succeeded, returning
8192 bytes and 41 entries. The partition map's SHA-256 is
`90dfd70ca61f0c8d4304f1997db8c438de4b238837c74711fe740e169b340a78`.
This phone exposes an Android USB serial but no USB serial descriptor in
Download Mode. The Download Mode protocol supplies a separate nonempty unique
identifier, verified on repeated entries. Keep those bindings private rather
than assuming they are interchangeable; require the protocol identifier,
model, firmware, CSC and physical USB port to match before a stock write.

The first PIT session ended with `--no-reboot`. A second connection in
the same Download Mode session failed with `Unexpected handshake response`
before the PIT read or requested reboot. No flash was attempted in that session.
The owner exited with Volume Down + Power. Android completed startup with the
same firmware, locked state and warranty bit zero. A fresh Download Mode
session then read an identical PIT and successfully requested a normal reboot;
ADB subsequently confirmed Android boot completion. Use a fresh Download Mode
session for each operation rather than reconnecting after `--no-reboot`.
`KG: Prenormal` also remains an unresolved
gate for future custom boot work; do not attempt to bypass it.

## Off-device kit

Keep firmware, tools, device identifiers and raw diagnostic records outside
the public repository, under:

`~/Library/Application Support/android-nixos/recovery/beyond2lte/G975FXXSGHWC2-VOD/`

The requested Samsung FUS version is:

`G975FXXSGHWC2/G975FOVFGHVK1/G975FXXSGHWC2/G975FXXSGHWC2`

The downloader resolved it to
`SM-G975F_5_20230309204351_xov8gwxduv_fac.zip.enc4` and writes a decrypted
ZIP locally. The completed ZIP is 5,686,832,070 bytes, with SHA-256:

`003029e50f39f186daa90e757f0a48460d7080a587a67a4bd81db342c48d6b3d`

All five package entries passed ZIP CRC and embedded TAR MD5 checks. The
private kit contains the full archive, an inventory, SHA-256 manifests and
the ten selected stock images. Each selected LZ4 stream decoded successfully;
both payload size and expanded sparse-image size fit the recorded UFS
partition. The bootloader package, modem package and original stock userdata
image are retained in the ZIP but excluded from this rehearsal's write plan.

Do not substitute the latest release: the recovery target is the currently
installed build. Local hashes detect later corruption; they are not an
independent manufacturer signature. The download used Samsung's FUS service
over HTTPS, with the model, region and exact version requested explicitly.

## Host tool review

The macOS universal release of [samloader 2.2.0](https://github.com/topjohnwu/samloader-rs/releases/tag/2.2.0)
runs on this Mac. Its release ZIP SHA-256 matches GitHub's asset digest:

`74578787146ad284ad285b00c1270b7db0ff8d31576f19159103bb1bf56cf808`

This establishes the downloaded tool version, not successful device flashing.
The [LineageOS device definition](https://github.com/LineageOS/lineage_wiki/blob/main/_data/devices/beyond2lte.yml)
currently selects samloader for this model's install workflow. Its Android
installation procedure is not the native NixOS target or a stock-restore test.

**Do not pass whole stock packages blindly.** In this release,
[package scanning](https://github.com/topjohnwu/samloader-rs/blob/2.2.0/odin/src/flash.rs)
automatically adopts a bundled PIT and sends it before image size validation.
The stock rehearsal must preserve the existing partition table and manufacturer
bootloaders. Prepare explicit stock image/partition mappings, compare their
expanded sizes with the phone's read-only PIT, and inspect the full plan before
any write. Do not use PIT replacement, erase, CSC-code changes or validation
bypass flags. Keep EFS, identity and calibration partitions outside the plan.

## Reviewed stock OS plan

The private plan allows exactly `SYSTEM`, `VENDOR`, `PRODUCT`, `DTB`, `DTBO`,
`BOOT`, `VBMETA`, `RECOVERY`, `CACHE` and `OMR`, each mapped to its corresponding
unmodified stock image. `PRODUCT`, `CACHE` and `OMR` come from the matching
CSC package; the other images come from AP. This is a same-build stock OS
restore with the original bootloader and modem preserved, not a full-device
rewrite or a test of restoring modified bootloaders.

The plan's SHA-256 is
`d91a852b0e020ed142edb70d1c5a85240ef9d481dc00198d8f1d4cbeb822aad3`.
The private wrapper defaults to an offline verification/plan mode. Its write
mode rechecks the pinned plan, archive, image and tool hashes; exact model,
firmware and CSC; private Android/Download Mode identity bindings; USB port;
locked state; at least 80% battery; and host AC power. It uses only explicit
partition arguments, records an attempt before starting, and refuses automatic
retries. The transfer runs with host sleep inhibited. The native tool reads
the current PIT and performs its size checks before sending image data.

The kit's scripts and bindings are for this inspected phone and archive only.
They are not a general installer, and do not authorize experimental NixOS writes.

## Stock transfer on 15 December 2026

The exact-device preflight passed with the phone at 91% and the Mac on AC power.
At 14:58 UTC the host began the ten-partition stock OS restore above. The tool
completed its session, requested a normal reboot and exited successfully at
15:00 UTC, after about 127 seconds. There was no bootloader, modem, PIT,
identity/calibration or direct userdata write.

The phone arrived at the standard Samsung Android Recovery menu for the
matching build, with no visible error. The owner selected **Reboot system
now** and confirmed the Android lock/home screen. ADB then confirmed boot
completion, the same model/build/bootloader/CSC, a locked bootloader, green
verified boot and warranty bit zero. The battery remained at 91%, USB powered.
The owner confirmed Settings opens, Wi-Fi lists nearby networks and Camera
shows a live preview. This did not test Wi-Fi association, calls, audio or
every hardware feature.

This successful rehearsal started from locked stock Android and restored the
same stock OS build. There was no deliberate factory reset or direct userdata
write. Recovery after replacing Android userdata or installing NixOS has not
been tested. The private wrapper requires working Android for preparatory
checks; the transfer itself uses Download Mode. Recovery without Android
needs a separately reviewed readiness procedure using physical Download Mode
entry and the verified stock-image plan. The wrapper is not a general
emergency installer.

## Physical Download Mode check

The device-specific [LineageOS button sequence](https://github.com/LineageOS/lineage_wiki/blob/main/_data/devices/beyond2lte.yml)
is: power off, hold **Volume Down + Bixby**, then connect USB to the computer.
At the warning screen, use only the brief **Volume Up / Continue** action
shown by the phone. Do not hold Volume Up or select device unlocking.

Record readable model, lock/security and rollback information, verify host
communication, and save any device-specific output privately. A PIT dump reads
the partition map; it is not authorization to write or replace that map.

With no transfer or write in progress, Samsung's documented exit is to hold
**Volume Down + Power** for about seven seconds until the device restarts.
See [Samsung's Download Mode guidance](https://www.samsung.com/us/support/troubleshooting/TSG01212623/).
Never use this to interrupt an active flash.

## Verification gates

- Exact model, installed build and regional properties: read through authorized ADB.
- Disposable data and account access: owner reports all data disposable and no accounts.
- Firmware archive integrity and per-image inventory: verified and saved off-device.
- Physical Download Mode entry and readable status: confirmed by the owner.
- Host protocol communication: fresh-session PIT/read/reboot passed; see reconnect limitation above.
- Exact stock partition plan and size/identity checks: prepared and offline verification passed.
- Same-build stock OS restore rehearsal: passed for the ten listed partitions.
- Android startup, Settings, nearby Wi-Fi discovery and camera preview: passed.

This establishes a limited stock restore baseline, not a recoverable native
Samsung port. Custom boot work still needs an exact-device boot/storage design,
recovery readiness without Android, resolution of the observed KG state and
separate authorization for unlocking or irreversible changes. Restoring stock
Android would not undo a future Knox warranty-fuse change.
