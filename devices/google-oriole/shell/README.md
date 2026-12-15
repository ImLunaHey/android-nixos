# Oriole launcher and PIN renderer

## Source and installed versions

The physical installation records below cover the launcher/PIN and saved
Wi-Fi updates on 13 December 2026. The current `oriole-shell` package also
applies the [connected application/sleep extension](connected.md) and the
[display-wake correction](../display-wake-reset.md). Those additional
changes are not established as a working installed upgrade.

The installed saved-Wi-Fi build suffered a display-wake reset. A separate
display-only RAM candidate produced one verified idle wake, followed by
an unexplained return to Fastboot. Offline checks do not establish its
long-term hardware stability. Onboard camera capture remains unverified.

## Layout and PIN behavior

The paired native process already owns DRM, touch, sleep, storage checks
and the watchdog. The installed December 13 seed has no layout reader.
This separate `oriole-shell` variant adds one. The original seed build and
its signed switch ABI remain unchanged. A userspace switch alone cannot
activate this renderer on the old image.

The personal host defines `oriole.ui.launcher` and `oriole.ui.lockscreen`.
Each generation supplies both as one immutable `etc/oriole/layout` file.
The process reads the current generation after stage 2 is online and
skips reloads while activation is in progress. It rechecks once a second
while the screen is on. Missing or rejected layouts select the original
launcher and a built-in keypad. A changed layout clears pending input
and locks again. The Nix validator and the runtime share [layout.h](layout.h).
Controls are drawn and hit-tested against the same rectangles.

The first boot prompts twice for a six-digit PIN. Only the hardware process
handles the keypad. The root-only settings directory holds a salt, Argon2id
verifier and corruption checksum in pin-v1. A temporary file, sync, no-replace
rename and readback precede the first unlock. A bad record or interrupted
initial creation blocks enrollment. A failed attempt delays touchscreen
entry by 2 to 64 seconds in RAM. Sleep clears partial input. Unlocking
consumes the whole gesture. A forgotten PIN has no reset button.

This is a touchscreen lock. It cannot protect the disk or Tailscale keys
from physical access. File removal, replacement, offline guesses and
booting a different image remain possible. The cooldown resets on reboot.
Only set up a new PIN while attending the first boot. If an enrolled
phone unexpectedly asks for a new PIN, stop. SSH, existing network
sessions and signed root deployments remain independent of the lock.

## Offline checks

Use an ARM64 Linux builder with Nix flakes enabled. Build the personal
generation separately and set SYSTEM to its store path on that builder.

```sh
nix build .#oriole-shell -o shell-result
nix build .#oriole-check-layout -o validator-result
layout="$SYSTEM/etc/oriole/layout"
sh devices/google-oriole/shell/check-layout.sh validator-result/bin/oriole-check-layout "$layout"
shell-result/bin/oriole-shell-test --layout "$layout"
```

The test binary uses a temporary directory for a synthetic credential.
ORIOLE_FRAMES=1 writes two 1080 × 2400 XRGB8888 frames to standard
output. These tests exercise native code without loading storage drivers
or accessing the phone. The package alone is not a boot image. The
boot-only variant requires a separate seal tied to the original boot
digest and volume. Keep the original boot and stock recovery kits.

## Paired update rehearsal, 2026-12-13

For a boot-only upgrade, use the original validated early archive, seed,
UUID, selector, pairing and deployment public key. The offline permanent
packer accepts an additional `--shell` ELF and a fresh `--update-nonce`
file with 64 lowercase random hexadecimal characters and a newline.
It replaces only the init symlink in the public archive, preserving the
original loader, Nix paths and seed. The existing slot opt-in remains
mandatory. After preparing the v4 image and hash footer, the offline
sealer takes `--shell` and the original boot image SHA-256 as
`--initial-sha256`. Never substitute a later upgrade digest. Verify the
sealed image, ramdisk and extracted kernel. All private images contain
device-specific material and belong outside the repositories.

The offline lab takes a copy of the initial sparse volume, its original
`original/boot.img` and a separate `candidate/boot.img`. Run
`check-permanent.sh LAB_DIRECTORY --shell` only in the isolated ARM64
builder. It compares the original digest with the filesystem pairing,
then places the candidate in the synthetic boot partition. The rehearsal
passed two stage 2 boots using the original seed. The mock slot changed
only the A success bit, persisted and needed no rewrite. Sketch, ink,
a user profile and home data survived. Both shutdowns remounted read-only
and the filesystem checks passed. A different UUID stopped before mount.
The vendor init route ran on a simulated recovery boot. This does not
establish recovery on hardware.

The separate native renderer checks exercised the configured and fallback
keypads with a synthetic PIN containing zero. The alternate launcher
and a rejected empty lock screen were built separately. The VM storage
test does not drive the physical display, run the interactive PIN flow,
or reproduce the active phone's Tailscale identity or switched generation.
The physical installation is recorded separately below.

## Physical installation, 2026-12-13

The owner confirmed backups or disposable files, account access and no
pending update or recovery. No personal backup was made by the host.
The owner authorized a signed layout switch, one boot_a flash, two
one-time Fastboot requests and one manually confirmed slot A success
bit. Booting the storage driver also repeats its 4 KiB fips self-test.
The PIN is local to the Pixel. Do not include PINs, verifier files or
Tailscale credentials in the recovery record.

The Mac checked the stock kit, old boot digest, deployment key,
device and volume binding, new kernel and ramdisk, image seal and
layout export. A signed 57,016-byte switch installed the layout from
nixos-configs commit `6102adf4d5af3d8926971697b559206bf6a6ebbf`.
SSH verified the active profile, layout file and running services with
an unchanged boot ID. The UI still came from the old boot image then.

The first confirmed Fastboot return reported the paired oriole on
the expected Mac USB port. Battery was at 89% and A was successful
with two tries. Fastboot read super and wrote only the 64 MiB boot_a
at 11:55 UTC. The image digest was
`d4138bd2c72f735513625e29df678a3a773623a589f5db7f6b5296795d956ff8`.
A became pending with three tries. B remained successful with one
try. The Mac started the first normal boot from storage.

The owner set a PIN, saw the configured launcher, tapped the manual
success control and confirmed the second one-time Fastboot request.
The Mac read successful A with two tries, successful B with one,
both bootable, no pending snapshot and the expected bootonce-bootloader
entry reason. Battery was 89%. The one-bit devinfo exception and both
misc approvals are spent. The host restarted from internal storage at
11:57 UTC with no further flash. Routine system switches do not flash
boot_a or require this acknowledgment.

On boot two the owner confirmed the existing PIN worked after restart
and display sleep. A paired Wi-Fi SSH login verified UID 1000, a new
boot ID, the switched generation and system profile, the expected
layout digest via both paths and systemd in the running state. The
kernel log reported that slot A was already successful and the local
store and home mounted. The Tailscale node came online after Wi-Fi
rejoined, with the same tailnet address and no health warnings.
Shields up, local DNS, no subnet routes and Tailscale SSH off were
unchanged. An outbound TSMP probe succeeded without another login.
The two-boot test leaves the bootloader unlocked and user data
unencrypted. It does not establish a combined stock restore.

## Wi-Fi on later boots

The subsequent [Wi-Fi update](reconnect.md) adds opt-in reconnection
before unlocking. SSH still requires a tap.

The [connected shell extension](connected.md) adds the browser and
camera actions and a separately confirmed Wi-Fi sleep rehearsal.
