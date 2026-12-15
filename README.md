# android-nixos

An independent project to run NixOS natively on the Google Pixel 6 and Samsung
Galaxy S10+ SM-G975F. The intended running system is Linux, NixOS and systemd,
with an experimental native touchscreen interface on the Pixel. Android userspace is not part of the
design; device bootloaders and necessary hardware firmware remain separate.

## Current status

The latest recorded Pixel hardware results are from 13 December 2026.
The installed system runs persistent NixOS stage 2 with a
[configurable launcher and PIN screen](devices/google-oriole/shell/README.md),
[opt-in saved Wi-Fi reconnection](devices/google-oriole/shell/reconnect.md),
and persistent Tailscale state. Local SSH still needs an on-screen tap.
The PIN is a touchscreen lock; storage remains unencrypted.

**Known fault:** the installed Pixel suffered a
[display-wake reset](devices/google-oriole/display-wake-reset.md).
A display-only correction passed offline checks and one owner-confirmed
idle wake in a RAM trial. That session later returned to Fastboot for an
unknown reason; long-term stability and an installed correction are not
established. The current `oriole-shell` source also includes
[browser, camera and connected-sleep extensions](devices/google-oriole/shell/connected.md)
and the display correction. The combined source is not a verified installed
release. Onboard camera capture has not been demonstrated.

The Samsung SM-G975F completed a [same-build stock OS restore
rehearsal](devices/samsung-beyond2lte/stock-recovery.md) on 15 December 2026
using this Mac and firmware `G975FXXSGHWC2`. Android 12 boots with a locked
bootloader, green verified boot and warranty bit zero. Settings, nearby Wi-Fi
discovery and camera preview work. The [offline Samsung build](devices/samsung-beyond2lte/build.md)
packages the pinned Omnipha kernel, exact board DTB, matching modules and a
NixOS RAM root. The full bundle passed offline build checks. Storage transports
and radios are disabled in this lab target.
Android boot packaging, native hardware boot and recovery from NixOS remain
unverified.

## Recorded Pixel milestones

The Pixel 6 now boots [NixOS stage 2](devices/google-oriole/permanent.md)
from internal storage on Google's 6.1.145 kernel. The owner confirmed
stage 2 and Fastboot verified successful slot A. The system, Nix store,
profiles, home and Sketch files live on unencrypted ext4. The paired
Mac [switched the running system over SSH](devices/google-oriole/permanent.md#pixel-ssh-switch-and-rollback-on-2026-12-13).
The new generation survived a normal restart. A signed rollback restored
the initial system without another reboot.
Recovery with both partitions changed remains unverified.

The Pixel 6 [ran native NixOS stage 2 in RAM](devices/google-oriole/full.md#pixel-result-on-2026-12-13)
using a small bootstrap and a verified system transfer over SSH. Systemd
reached multi-user mode with zero failed units. An unprivileged user
fetched, verified and installed GNU Hello with Nix and ran it from a
fresh SSH login. Packages and home files in this session reset on reboot.

The earlier [stage 1 installation](devices/google-oriole/combined.md)
preceded stage 2.
It booted twice from internal storage and restored the same Sketch
drawing and ink on the second boot. Google’s kernel runs the NixOS
interface without Android userspace. The ext4 volume is unencrypted.
[Wired charging](devices/google-oriole/power.md#wired-charging-verified-on-2026-12-13)
was verified with the Mac USB connection on the installed networking build.
Recovery from the combined installation remains unverified.

In an earlier boot-only test the Pixel 6 [booted NixOS stage 1 twice in succession](devices/google-oriole/inspection.md#consecutive-installed-boots-2026-12-13)
from the same installed boot image. The first boot marked slot A
successful. The second read that flag at startup and left both tries
available. Fastboot confirmed the result before Android ran. The trial
kept Android userdata intact. Google's boot image was restored afterward.

An [earlier trial](devices/google-oriole/inspection.md#installed-boot-trial-2026-12-13)
missed Fastboot and spent an extra try. The new
[one-time request](devices/google-oriole/fastboot-return.md) reached
Fastboot twice from RAM and from installed trials with slot A
[pending](devices/google-oriole/inspection.md#installed-fastboot-return-2026-12-13)
and successful.

The Pixel 6 [saved a Sketch drawing and its ink colour](devices/google-oriole/persistence.md)
on an unencrypted ext4 volume in `userdata`. The owner confirmed both
survived a restart between two NixOS RAM boots. This erased Android
data. The [stock recovery rehearsal](devices/google-oriole/inspection.md#targeted-stock-recovery-rehearsal-2026-12-13)
restored Google's boot image and reset Android. The [paired acknowledgment build](devices/google-oriole/slot-success.md)
passed a simulated update and second boot in QEMU. A cold NixOS power
cycle remains untested on the Pixel.

The Pixel 6 ran an [interactive NixOS stage-1 interface](devices/google-oriole/interface.md)
from RAM with systemd as PID 1 and no Android userspace. The
[live RAM build](devices/google-oriole/live.md) has no fixed end time.
The owner returned to Android through the live restart menu after
5 minutes 48 seconds. The latest build includes
[display sleep and wake](devices/google-oriole/live.md#display-sleep).
The Pixel also resumed from a manual
[system suspend-to-idle test](devices/google-oriole/live.md#system-suspend)
after about eight seconds with touch working. A separate
[deep suspend trial](devices/google-oriole/deep-suspend.md) woke from
the RTC alarm after 7.172 seconds with both firmware power-down counters
advanced. The owner then confirmed that the
[live interface](devices/google-oriole/live.md#interactive-deep-sleep-image-on-2026-12-13)
woke automatically from deep sleep with the display and touch working.
Charging during suspend remains unverified. In earlier tests the owner opened
Sketch, Stopwatch and System before the automatic return to stock Android.
The [display](devices/google-oriole/display.md) ran at 1080 × 2400 and
60 Hz. A separate [touch test](devices/google-oriole/touch.md) tracked four
fingers. The [battery monitor](devices/google-oriole/power.md) reads the
fuel gauge and wired input status. [Wi-Fi discovery](devices/google-oriole/wifi.md)
displayed nearby networks and signal levels. The UK build verified GB in
the firmware and Linux before both passive scan requests. In a separate
[connection test](devices/google-oriole/wifi-join.md) the Pixel joined a
WPA2 network, obtained an IPv4 address via DHCP and installed a default
route. The [installed networking update](devices/google-oriole/network.md)
preserved Sketch and ink across two boots. The Pixel verified internet
access and a Mac opened an interactive non-root SSH shell over Wi-Fi.
These earlier builds require joining Wi-Fi and enabling SSH after each
restart. The later installed shell can remember one network, as described above.
The [USB serial test](devices/google-oriole/usb.md) still
times out. The diskless NixOS build boots in ARM64 QEMU. The Galaxy S10+
has no verified native boot.

- [Google Pixel 6 / oriole](devices/google-oriole/README.md)
- [Samsung Galaxy S10+ SM-G975F / beyond2lte](devices/samsung-beyond2lte/README.md)

## Recovery requirement

Both ports must preserve a tested route back to stock Android. Follow the
[recovery requirements](docs/recovery.md) before any experimental device writes.
Preserve manufacturer bootloaders and partition tables; establish an off-device
stock restore kit and test recovery before flashing NixOS. The [Pixel 6
rehearsal](devices/google-oriole/inspection.md) succeeded with intact stock
recovery. A stock reset also returned the Pixel to Android Welcome
after replacing only userdata with ext4. The full Pixel factory script
and recovery after replacing both targets remain untested. The Samsung
[stock OS rehearsal](devices/samsung-beyond2lte/stock-recovery.md) passed from
locked stock Android with userdata retained; recovery from NixOS or changed
userdata remains untested.

Restoring Android does not guarantee restoration of all original security state:
the S10+'s Knox fuse can be permanently tripped by a custom kernel. There is no
absolute guarantee of recovery from every hardware or flashing failure.

## Structure

- `flake.nix`: Nixpkgs input, shared NixOS module and development tools.
- `modules/base.nix`: shared NixOS settings.
- `devices/`: hardware research, device configurations and diagnostics.

Each port composes the shared module with its own kernel, device tree,
firmware, initrd, boot-image format and storage configuration. There is no
universal phone image. Pixel hardware results and Samsung offline artifacts
have separate validation records; the Samsung bundle is not a flashable image.

Mobile NixOS is a candidate library for boot and image generation. Existing
postmarketOS device work can supply kernel patches and hardware knowledge.
Neither requires adopting another project's root filesystem or desktop setup.
Dependencies and any reused code must retain their upstream attribution and
licensing information.

## Development

With Nix installed and flakes enabled:

```sh
nix flake check --no-build --all-systems
nix develop
```

`flake.lock` pins Nixpkgs for the builds.
The development shell provides Git, the device-tree compiler and Android
platform tools. The latter are host utilities for device investigation; their
presence does not imply an Android runtime or Samsung fastboot support.

See the [Pixel build and QEMU instructions](devices/google-oriole/README.md)
and [Samsung offline build instructions](devices/samsung-beyond2lte/build.md).
Building requires an ARM64 Linux builder. The development shell supports ARM64
macOS and ARM64 or x86-64 Linux. The pinned Nixpkgs dropped Intel macOS.

Commit messages and PR titles use Conventional Commits. The required
`Validate PR title` check runs on PR creation, title edits and new commits.
Changes to `main` go through PRs and squash merges use the PR title.

## Porting milestones

The Pixel has completed several of these steps in the recorded experiments;
Samsung has completed device inspection, a limited stock restore rehearsal
and native kernel source research, followed by a validated offline RAM-root build.
Recovery and hardware verification must be established separately for each phone.

1. Record each device's exact model, bootloader state and firmware version;
   prepare its stock restore kit and document irreversible changes.
2. Verify hardware recovery entry and rehearse stock restoration with the owner
   before experimental flashing. Record the result per device.
3. Select and pin a kernel with evidence of native Linux boot on that device.
4. Package its kernel, device tree and necessary firmware in Nix.
5. Build the device-specific boot image and boot NixOS to a shell over USB,
   preferring a verified temporary boot with RAM-backed storage.
6. Add persistent storage within the recovery constraints and verify repeatable
   boot before adding a mobile UI.
7. Track display, touch, Wi-Fi, audio, modem, charging and suspend separately,
   recording the tested image revision and results for each device.

Useful starting points:

- [Mobile NixOS porting guide](https://mobile.nixos.org/porting-guide.html)
- [Mobile NixOS sources](https://github.com/NixOS/mobile-nixos)
- [postmarketOS device packaging](https://gitlab.postmarketos.org/postmarketOS/pmaports)
