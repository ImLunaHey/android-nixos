# Internet and SSH on the Pixel 6

`oriole-network` runs the NixOS stage-1 interface in RAM with the matching
Google kernel. It does not start the storage driver or mount the installed
userdata volume. The installed image and saved drawings remain separate.
Restarting discards the shell workspace and live Wi-Fi settings.

## Boot-only update for the installed system

`oriole-network-update` adds the same controls to the
[installed interface](combined.md). It mounts the existing volume for
Sketch. The SSH account has a temporary workspace and no access to the
root-only settings and files directories. After each reboot, rejoin
Wi-Fi and enable SSH manually. On the first pending boot the radio stays
off until the next boot has read a successful slot record.

This path requires the private device record, original volume UUID,
original boot image, stock recovery kit and a fresh host key and nonce.
Follow the [recovery requirements](../../docs/recovery.md). Never
rebuild or reflash userdata for this update. Keep the original installed
image and the signed Google recovery image separately. A boot flash
clears the slot success flag. Each new acknowledgment and one-time
Fastboot request needs separate authorization.

Build the stage with `nix build .#oriole-network-update`. Use
`pack-installed.py` with the existing UUID, `--allow-slot-success`,
`--pairing` and `--update-nonce`. Supply 32 random bytes encoded as
64 lowercase hexadecimal characters and a newline in the nonce file.
After the [installed v4 packaging steps](slot-success.md), use
`seal-trial.py` with `--initial-sha256` set to the original boot hash
bound to this volume. Verify the final footer, stock kernel, selector,
ramdisk, identity, SSH pairing, UUID and image size and hash offline.

The update retains the original `/.boot-sha256` on ext4. Its seal hashes
the ASCII hex of SHA-256 over the original hash and fresh nonce (both
without newlines), followed by the full boot image with the 64-byte
seal field zeroed. The field precedes the AVB footer. Before allowing
acknowledgment the running image recomputes this using the volume
record, RAM nonce and actual boot_a. This checks consistency. The
bootloader is still unlocked and the custom image is unsigned.

For an offline upgrade test supply the original boot image, ramdisk
and manifest in `initial/` alongside `candidate/` and the original
`oriole-state/` fixture to `check-installed.sh`. It creates a drawing
using the original build, rejects a stale boot image, then checks the
updated build twice, including acknowledgment, data preservation,
wrong-volume refusal and the route to stock init. The USB host must
independently verify successful A before the second hardware boot.

## On the phone

1. On this GB7N6 in the UK, open **Wi-Fi** and follow the
   [WPA2 join steps](wifi-join.md). Keep the password on the phone.
2. **Check internet** makes an IPv4 HTTPS request to
   `https://cache.nixos.org/nix-cache-info` as UID 1000. It checks the
   server certificate against the packaged CA bundle and looks for the
   expected store directory. The contact is optional. A captive portal or
   DNS failure may still leave local SSH usable.
3. On a trusted LAN, tap **Start SSH**. Use the displayed IPv4 address
   from the paired computer. **Stop SSH** closes the listener and current
   connection. Display sleep alone leaves SSH enabled.

The server accepts one connection at a time on the private IPv4 address
of wlan0, port 2222, from a private address on the same subnet. Dropbear
accepts the paired Ed25519 key for `luna` only. Root login, passwords and
TCP forwarding are disabled. The login directory is root-owned. Change
to `~/work` for writable RAM space. The shell provides BusyBox and curl.
There is no desktop, package manager or persistent home in this image.

The DHCP client makes one join attempt per boot and stops before the
lease expires. There is no renewal or automatic reconnect. SSH has a
ten-minute idle timeout. The software clock uses the private packaging
time as a lower bound without setting a hardware clock. Old images can
misjudge certificate validity. Check the clock and use a fresh build
if needed. Never disable certificate or host key checks to connect.

## Private build

Follow the [recovery rules](../../docs/recovery.md), [stock input
checks](wifi.md#host-build) and [live guard tests](live.md). Build
`nix build .#oriole-network -o result-network` on aarch64-linux.
Keep keys outside the repository, Nix store and build inputs. In a
private directory with the verified modules and firmware, set `repo`
to the project path. Generate a new pairing for each image.

```sh
umask 077
mkdir -m 700 pairing
ssh-keygen -t ed25519 -f pairing/client
dropbearkey -t ed25519 -f pairing/phone.key
dropbearkey -y -f pairing/phone.key | awk '/^ssh-ed25519 / {print $1, $2}' > pairing/phone.pub
printf 'oriole-live ' > pairing/known_hosts
cat pairing/phone.pub >> pairing/known_hosts
python3 "$repo/devices/google-oriole/pack-interface.py" \
  "$repo/result-network/initrd" ftm5.ko packed.lz4 --wifi-dir . \
  --join --live --pairing pairing
```

The packer copies the client public key and the phone's private host
key. Keep the ramdisk, boot image and any expanded copies private.
Only the client machine needs the private login key. Use the paired
host key from packaging even on the first connection.

```sh
ssh -F /dev/null -o IdentitiesOnly=yes -o IdentityAgent=none \
  -o StrictHostKeyChecking=yes -o HostKeyAlias=oriole-live \
  -o UserKnownHostsFile=pairing/known_hosts -o GlobalKnownHostsFile=/dev/null \
  -i pairing/client -p 2222 "luna@$pixel_ip"
```

## Pixel check on 2026-12-13

The private image passed the stock-kernel QEMU live guard and restart
checks. In a separate isolated test, the packaged Dropbear accepted a
temporary test key for UID 1000 and rejected root login. The test account
could not read the host key.

Fastboot reported successful slot A before a single temporary boot.
On the Pixel, the Mac verified the pinned host key and opened a command
session and an interactive terminal as `luna` (UID and GID 1000).
The phone reported NixOS 27.05 initrd on Google's 6.1.145 kernel.
The account could write in `~/work` and could not read `/etc/phone.key`.
Both shells retrieved the expected Nix cache metadata over verified HTTPS
using DNS. The interactive test used curl's default trust configuration.
The software clock was about two minutes behind the host. No SSH
connection was left open. No boot or userdata image was flashed.

The live pairing was specific to that session. The dedicated login key
has no passphrase and is protected by the Mac account's file permissions.
Keep the host image and pairing private.

## Connecting to the installed build

The [Mac shortcut](ssh-pixel) expects `client`, `address` and
`known_hosts` in `~/Library/Application Support/android-nixos/ssh/oriole`.
Use a private directory with mode 0700 and key permissions 0600. Pin
the public host key from this update under `oriole-installed` instead
of using the live image's key. The same client key can be paired with
the new image using its public half. Never copy the private login key
to the phone.

Run `ssh-pixel` for a shell or `ssh-pixel id` for a command. If the
address changes, set `PIXEL_IP` to the private IPv4 address displayed
on the phone for that invocation. Stop on a host key mismatch.

## Offline update checks on 2026-12-13

The original build saved a drawing on the disposable volume in QEMU.
The updated build rejected a stale simulated boot partition, then
restored the drawing and ink on both normal test boots. It checked the
full image, changed only the simulated success bit once and preserved
the original volume digest. The wrong UUID stopped startup before any
mount. The recovery route reached stock init in QEMU. Physical recovery
with the combined installation remains untested.

| Artifact | SHA-256 |
| --- | --- |
| Original boot image bound to the volume | `1c1614a4767ab6c920748837d2201254b743882ca78836b90942fd31d4185902` |
| Public update cpio | `26889b9c273b1f11c80de1ee962078e62a84e5cf72c19b86ce972c4c0b969eb3` |
| Private update ramdisk | `09c82232b5322079d46f071301180647ce65d4436c151c14e425e9c52dbe7f43` |
| Sealed boot image | `5794e4fce33039fa96ced9f15e563f4e5c5db1d0ede52333161c983ce344488e` |

## Installed update on 2026-12-13

The owner approved a single boot_a update, one success-bit write and
one Fastboot request with no pending recovery or system update. The
owner confirmed everything needed was backed up or disposable. The
host made no personal backup. It reverified the Google archives, signed
stock boot and platform tools before flashing.

Hardware Fastboot entry showed the expected Pixel and port, 100% battery,
successful A with two tries and successful B with one. Fastboot wrote
only the 64 MiB boot_a at 02:42:13 UTC. A became pending with three
tries. The first boot restored the original drawing and ink. The owner
confirmed the one acknowledgment and returned to Fastboot. The host
read successful A with two tries, B unchanged, both bootable, and
`bootonce-bootloader` as the entry reason. Both exceptions are spent.
The second normal boot started at 02:43:55 UTC with no intervening flash
or slot change. Each installed boot runs the standard UFS self-test.

The owner confirmed successful A and restored Sketch state on boot two,
then joined Wi-Fi, verified internet access and enabled SSH. The Mac
verified the installed host key, connected as UID 1000 and confirmed
the ext4 volume was mounted. This user had a writable RAM workspace
and could not read the drawing, device record, nonce or private host key.
Both a remote command and an interactive terminal retrieved the Nix
cache metadata over HTTPS. The sessions were closed and SSH left enabled.
Network credentials, SSH enablement and shell files reset on restart.
