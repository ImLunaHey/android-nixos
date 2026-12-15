# Samsung Galaxy S10+ SM-G975F

- Model confirmed through ADB: `SM-G975F`.
- Device: Galaxy S10+.
- Codename: `beyond2lte`.
- SoC: Samsung Exynos 9820.
- Architecture: AArch64.
- Project status: stock restore baseline tested; the native kernel and NixOS
  RAM-root bundle passed offline build checks. Native hardware boot is unverified.
- Recovery status: physical Download Mode and same-build stock OS restore tested;
  recovery from NixOS or changed userdata remains untested.

See the [stock recovery rehearsal](stock-recovery.md) for the exact firmware,
regional match, host-tool review, successful Android/hardware checks and limits.

The [native kernel research](kernel-research.md) recommends a pinned Omnipha
Exynos 9820 source tree for the first offline NixOS build. It records the
secondary U-Boot/UEFI path, required configuration changes, reported hardware
support and the remaining 8 GB board/recovery checks. The
[offline build record](build.md) documents the Nix targets, configuration,
artifact checks and limitations. No custom boot is authorized.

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
| CSC / region | `G975FOVFGHVK1` / `VOD`, UK (`GB`) |
| Security patch | 2023-03-01 |
| Lock properties | `ro.boot.flash.locked=1`, `ro.boot.vbmeta.device_state=locked` |
| Verified boot | `green` |
| Warranty property | `ro.boot.warranty_bit=0` |
| Battery | 86%, USB powered, 4227 mV, 27.6 °C |

These are the initial Android-reported observations. The subsequent
[Download Mode inspection](stock-recovery.md#download-mode-observations)
independently confirmed lock, warranty and rollback information. The stock
kit matches the inspected build and regional CSC.

The owner reports a damaged screen: the display is visible and touch mostly
works. Physical Download Mode entry, readable prompts and return to Android
have since been demonstrated. Authorized ADB communication works.

This inspection read only targeted system properties and battery status;
it did not reboot, unlock, flash or write to the phone. The later stock restore
is recorded separately. Android subsequently booted with the same firmware,
locked state, green verified boot and warranty bit zero; the owner confirmed
Settings, nearby Wi-Fi discovery and camera preview work.

## Port and recovery requirements

Follow the [recovery requirements](../../docs/recovery.md). Preserve Samsung's
bootloader, partition table and EFS/calibration data. Establish an exact-model
stock restore through Download Mode before experimental flashing. A custom
kernel can permanently trip Knox; reinstalling Android does not undo that fuse
or restore affected Samsung services.

Use the S10+ device definition. S10 (`beyond1lte`) and S10e (`beyond0lte`) work
may be useful for shared Exynos drivers, but their device trees and images must
not be assumed compatible with this phone.

Before selecting an installation method, complete the boot-chain and
exact-device checks identified in the [kernel research](kernel-research.md).
Samsung's download/recovery workflow needs its own implementation; do not copy
Pixel fastboot or partition instructions into this target.

The first target is the same shared NixOS userspace reachable over USB, using a
kernel and boot-image recipe validated for SM-G975F. A mainline kernel running
Android is useful driver research, but does not itself demonstrate native NixOS
support.

Additional references:

- [LineageOS device information](https://wiki.lineageos.org/devices/beyond2lte/)
- [postmarketOS S10+ device information](https://wiki.postmarketos.org/wiki/Samsung_Galaxy_S10%2B_(samsung-beyond2lte))
- [Existing S10+ board configuration](https://github.com/whatawurst/android_device_samsung_beyond2lte/blob/lineage-17.1/BoardConfig.mk)

The board configuration is historical reference material, not a selected kernel
or an installation recipe. Confirm all storage and image details on the actual
phone before using them.
