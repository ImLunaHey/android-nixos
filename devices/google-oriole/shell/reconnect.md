# Remember Wi-Fi on the installed Pixel 6

This optional [shell patch](rejoin.patch) is for the GB7N6 on the
verified UK build. Use it only in the UK with a network you can join.
The previous bootstrap and the RAM images still require a manual join.

1. After the installed slot has been verified and restarted, unlock
   the Pixel and join a visible WPA2 Personal network in Wi-Fi.
2. Once the IPv4 address appears, tap **Remember on boot**. Look for
   **Saved for boot**. Saving a different connection replaces the
   single profile only when you tap **Replace saved Wi-Fi**.
3. After a normal restart, leave the screen locked. The radio starts
   when stage 2 is online with a successful boot slot and a valid PIN
   record. The firmware and kernel must both report GB. The UI checks
   for a matching visible WPA2 network during passive discovery, then
   checks association, cipher and DHCP before reporting **Reconnected**.
4. **Forget saved Wi-Fi** removes the saved profile for future boots.
   It leaves a current connection running. **Forget saved** is available
   from discovery when the saved network is absent. If authentication
   times out, use **Choose network** when offered.

No profile means no automatic radio startup. A pending slot does not
start the radio. The experimental suspend actions stay unavailable
after radio startup until a restart without Wi-Fi. Display sleep and
the PIN continue to work. Automatic joining does not enable SSH.
Tailscale can use the connection before unlock. Enabling local SSH is
still a separate on-screen action.

## Limits and privacy

- The supported network names are the same printable names that the
  [discovery page](../wifi-join.md) accepts. There is one startup
  discovery window of 15 seconds after the passive scan request and
  an association timeout of 20 seconds. There is no periodic search
  for an out-of-range network or automatic DHCP renewal. A lease or
  manager failure may require a restart.
- The [profile code](remember.h) saves only an explicitly selected
  network name, its derived WPA2 key and an integrity checksum in the
  root-only settings directory. The record uses mode 0600, atomic
  replacement, sync and readback. A malformed, symlinked or overly
  permissive record cannot trigger a join. The checksum detects
  corruption, not deliberate substitution by someone with disk access.
- The keyboard passphrase stays out of the persisted profile, CLI
  arguments and Nix store. The network key is usable without knowing
  that passphrase. The PIN does not encrypt this disk. Treat the
  profile, device logs and any copies of userdata as private. Removing
  a profile does not securely erase old blocks. Rotate the network
  password if the phone or a copy of its profile is lost.

## Verification

Build the [shell](README.md) with the same pinned port. The native
tests use synthetic network names, a standard WPA2 test vector, a
disposable private directory and a local control socket. They check
the saved key, exact SSID, security type and regulatory gates,
supplicant commands, failed connection cleanup, manual override, file
permissions, corruption, symlinks, forgetting and SSH remaining off.
Only a physical boot with a saved profile can establish reconnect on
this Pixel.

On 2026-12-13, the ARM64 build passed the native checks and 28 host
regression tests passed. The sealed 64 MiB candidate has SHA-256
`c28e52f1aa294281c4505db15386886157c184387ac3038a5fcc10967c6474a4`.
The stock kernel matched. The offline lab reached stage 2 twice with
a copy of the original volume, restored Sketch and the user profile,
and passed filesystem checks. It acknowledged the simulated A slot
only once, rejected a different volume before mount and selected
vendor init on the recovery route. This does not establish recovery
on the physical phone with both boot and userdata changed.

## Device update, 2026-12-13

The owner approved saving one derived credential before unlock,
a single boot_a flash, one on-device acknowledgment, two confirmed
Fastboot requests, the storage self-tests and an ordinary reconnect
restart. The owner confirmed backups or disposable files, account
access and no pending recovery or update. The host did not back up
personal files.

The stock kit, bootloader and modem versions, paired device, USB port,
volume binding, original boot digest, image seal, deployment signer
and candidate checksums matched. Battery was 89%. At 12:10 UTC,
Fastboot read super, wrote boot_a only and reported A pending with
three tries. The host confirmed B unchanged and started NixOS with
the existing userdata and generation. There was no slot change,
firmware update, wipe or relock.

The owner confirmed marking A successful once and returning to Fastboot.
The host read both slots successful and bootable, A with two tries and
B with one, 89% charge, no pending snapshot and the expected one-time
request. The two misc approvals and the devinfo exception are spent.
The second installed boot began at 12:13 UTC.

## Verified reconnect

After the update the owner joined a network on the phone, selected
**Remember on boot**, confirmed **Saved for boot** and restarted
normally. The phone stayed locked for at least 60 seconds. The owner
then saw **Reconnected** with SSH off and enabled SSH manually.
The paired Mac verified a new boot ID, the same deployed generation
and both layout paths, a healthy system and a non-root login. The
login could not read the saved profile. The following events came
from this physical boot, in seconds of kernel uptime.

| Seconds | Event |
| ---: | --- |
| 0.61 | Slot A already successful |
| 26.56 | Radio loaded and wlan0 registered |
| 28.81 | GB verified before discovery |
| 31.95 | Saved network selected after GB recheck |
| 32.49 | WPA2 authenticated and region checked |
| 32.99 | DHCP address and default route verified |

No manual join appeared in the boot log. Tailscale retained its node
address and restrictive settings, reported no health warnings and
reached an authorized peer. This test covers a nearby saved network
at boot. It does not demonstrate roaming, long outages or DHCP renewal.
