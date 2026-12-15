# Samsung Galaxy S10+ SM-G975F

- Model confirmed through ADB: `SM-G975F`.
- Device: Galaxy S10+.
- Codename: `beyond2lte`.
- SoC: Samsung Exynos 9820.
- Architecture: AArch64.
- Project status: hardware available for inspection; no kernel selected or image tested.
- Recovery status: unverified; Download Mode and stock restore rehearsal pending.

## Read-only inspection, 15 December 2026

The owner connected the S10+ to the Mac. A read-only macOS USB registry
query detected `SAMSUNG_Android`, vendor `SAMSUNG`, USB VID:PID `04e8:6860`.
ADB initially listed no devices. After the owner enabled USB debugging
and authorized the Mac, targeted Android properties confirmed the model
and firmware below. No serial numbers or other unique identifiers are
recorded here.

| Field | Android-reported value |
| --- | --- |
| Model | `SM-G975F` |
| Device / product | `beyond2` / `beyond2lteeea` |
| Hardware / board | `exynos9820` / `universal9820` |
| Android | 12 |
| Build | `SP1A.210812.016.G975FXXSGHWC2` |
| Bootloader | `G975FXXSGHWC2` |
| Security patch | 2023-03-01 |
| Lock properties | `ro.boot.flash.locked=1`, `ro.boot.vbmeta.device_state=locked` |
| Verified boot | `green` |
| Warranty property | `ro.boot.warranty_bit=0` |
| Battery | 86%, USB powered, 4227 mV, 27.6 °C |

These are Android-reported observations. Download Mode lock, warranty and
rollback information have not been independently inspected. The product
string alone does not establish the exact stock restore package or CSC.

The owner reports a damaged screen: the display is visible and touch mostly
works. Confirm that recovery/download prompts can be read and operated
before relying on those paths. Authorized ADB communication now works.

Next, establish the compatible off-device stock firmware kit, exact restore
procedure and physical recovery/download entry before any experiment.
This inspection read only targeted system properties and battery status;
it did not reboot, unlock, flash or write to the phone.

## Port and recovery requirements

Follow the [recovery requirements](../../docs/recovery.md). Preserve Samsung's
bootloader, partition table and EFS/calibration data. Establish an exact-model
stock restore through Download Mode before experimental flashing. A custom
kernel can permanently trip Knox; reinstalling Android does not undo that fuse
or restore affected Samsung services.

Use the S10+ device definition. S10 (`beyond1lte`) and S10e (`beyond0lte`) work
may be useful for shared Exynos drivers, but their device trees and images must
not be assumed compatible with this phone.

Before selecting an installation method, record the phone's firmware and
bootloader state and inspect the current native Linux port for this exact model.
Samsung's download/recovery workflow needs its own implementation; do not copy
Pixel fastboot or partition instructions into this target.

The first target is the same shared NixOS userspace reachable over USB, using a
kernel and boot-image recipe validated for SM-G975F. A mainline kernel running
Android is useful driver research, but does not itself demonstrate native NixOS
support.

References to inspect:

- [LineageOS device information](https://wiki.lineageos.org/devices/beyond2lte/)
- [postmarketOS S10+ device information](https://wiki.postmarketos.org/wiki/Samsung_Galaxy_S10%2B_(samsung-beyond2lte))
- [Existing S10+ board configuration](https://github.com/whatawurst/android_device_samsung_beyond2lte/blob/lineage-17.1/BoardConfig.mk)

The board configuration is historical reference material, not a selected kernel
or an installation recipe. Confirm all storage and image details on the actual
phone before using them.
