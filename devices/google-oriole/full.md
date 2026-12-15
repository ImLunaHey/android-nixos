# Pixel 6 native NixOS stage 2

The `oriole-split` target loads a complete NixOS configuration into RAM
on the Pixel 6 GB7N6. The earlier `oriole-full` target bundles the same
system in one image and remains useful for emulator testing. The RAM test left the [stage 1 installation](combined.md)
in place. A restart discards this session, including its home directory,
Nix profile and network state. The live system does not load the UFS
storage driver. The saved Sketch files stay on the phone and are
unavailable in this session.

## Two-part boot

The single-file candidate transferred successfully on 2026-12-13, then
the phone returned to Fastboot with `reboot bootloader`. Both slots
remained successful and the retry counts stayed at 2 and 1. No log
established the cause. The new bootstrap uses the 64 MiB image format
previously accepted for the live network session.

Build `nix build .#oriole-split -o result-split`. In a private directory,
run the packer with the same matching inputs and a separate phone host pin.

```sh
python3 -B "$repo/devices/google-oriole/pack-full.py" \
  "$repo/result-split/initrd" "$drivers" "$pairing" generic.lz4 \
  --payload "$repo/result-split/payload.tar.gz"
```

The bootstrap uses the same v4 packaging checks as the single-file image
below with a 67,108,864-byte footer extent and `rdinit=/init`. This is
still a **RAM-only** image. It lacks the installed recovery selector.
Never use it to update a partition. The payload contains the system
closure, registration and init link. The boot image pins its exact
SHA-256 and size limit. It has no general-purpose remote root command.

For an offline test only, copy the payload into a disposable directory
as a regular file named `lab-input`. Make a third archive there.

```sh
printf 'lab-input\n' | cpio -o -H newc -R 0:0 | lz4 -l -c > lab.lz4
cat vendor unpacked/ramdisk lab.lz4 > combined.initrd
```

Use the QEMU invocation below with this combined file. Use
`check-full.py --split` for the log. QEMU feeds the test file to the
same FIFO used by SSH. Keep this extra archive out of the boot image.

The touchscreen, thermal checks and watchdog run during the transfer.
When System says **Awaiting upload**, join Wi-Fi and enable SSH.
Use the independently pinned Mac client with `payload.tar.gz` on stdin.
Until activation completes, the server forces a write to one FIFO as
luna. The receiver copies bounded input to a root-only RAM file. It
verifies the digest before opening the archive. A mismatch stops startup
and leaves the power controls available. An interrupted transfer needs
a new RAM boot. A successful transfer swaps the bootstrap store for
the full one. The NixOS service adopts the existing UI process and a
successful daemon check enables the normal unprivileged shell.

## How it starts

The existing Google 6.1.145 kernel runs the Oriole bootstrap. It checks
the board and kernel, prepares the character devices needed without
devtmpfs, starts the restart guard and hands PID 1 to the system's NixOS
init script. Activation populates /etc and registers the store in RAM.
Systemd runs the touchscreen and hardware monitor, the system bus and
the Nix daemon. The UI keeps control of module loading, power and Wi-Fi.
There is no Android userspace in the running system.

System shows **NixOS stage 2**. Use Wi-Fi to join a trusted LAN and
start SSH on demand. The [network limits](network.md) still apply.
Use a separate host key pin for this image. The root-owned login directory
holds the authorized key. The shell uses `/home/luna/work` as HOME.
There is no sudo or root login. The user has no trusted Nix privileges.
Use signed binary substitutes or existing store objects. Local builds are
disabled because this kernel lacks namespaces required by the sandbox.
There is no local nixpkgs checkout or flake registry bundled in the image.

Check the session as luna with these commands.

```sh
nixos-version
systemctl is-active multi-user.target oriole-ui.service oriole-check.service nix-daemon.service
systemctl --failed --no-pager
nix store info --store daemon
nix-store -q --hash "$(readlink -f /run/current-system)"
```

## Single-file build and checks

Read [recovery](../../docs/recovery.md) before any device work.
Use an aarch64-linux builder and a private directory outside the source
tree. The build uses the project's pinned nixpkgs. Keep pairing keys,
stock images and private drivers out of the Nix store.

```sh
nix build .#oriole-full -o result-full
python3 -B -m unittest discover -s devices/google-oriole
python3 -B devices/google-oriole/pack-full.py result-full/initrd \
  "$drivers" "$pairing" "$private/test.lz4"
```

The public archive contains two newc streams, one for the root layout
and registration file and one for the complete system closure. The
packer checks both, adds the exact touch and Wi-Fi inputs and the
[private pairing](network.md), then verifies a legacy LZ4 round trip.
Use the [stock kernel and v4 header](handoff.md) with `rdinit=/init`.
Use the same AVB hash parameters as the [boot trial](install.md) with
a temporary file size rounded to 4096 bytes including 73728 bytes of
footer space. The hash footer provides integrity checks only. Verify the
footer and compare the unpacked kernel and ramdisk byte for byte.

**Never flash this image.** It exceeds the 64 MiB boot partition. Check
the exact device's Fastboot transfer limit independently. Keep the
private image and its digest off the phone. To emulate, use the verified
uncompressed Image, original vendor ramdisk and unpacked generic ramdisk.

```sh
cat vendor unpacked/ramdisk > combined.initrd
timeout 300 qemu-system-aarch64 -machine virt,accel=tcg -cpu max -smp 3 -m 4096 \
  -nodefaults -display none -serial stdio -no-reboot -nic none \
  -kernel Image -initrd combined.initrd \
  -append 'console=ttyAMA0 earlycon=pl011,0x9000000 loglevel=8 panic=1 rdinit=/init printk.devkmsg=on systemd.log_target=kmsg systemd.journald.forward_to_console=1' \
  > verified.log 2>&1
python3 -B "$repo/devices/google-oriole/check-full.py" verified.log
```

Only the emulated board skips the 18-second hardware startup limit.
It tests suspend to idle and deliberately stops its heartbeat to check
the restart guard. QEMU cannot establish that the bootloader will accept
the transfer or that the panel, charging or Wi-Fi work on the phone.

## Offline validation on 2026-12-13

The private v4 candidate was 252,272,640 bytes. Its SHA-256 was
`fdf9a429913a3d7871a8be2937d1744287a91f56ac48db46c7904bd528bd2021`.
The unpacked generic ramdisk matched the private archive. QEMU booted
that payload with the verified vendor ramdisk and reached multi-user
mode. The Nix daemon reported an untrusted client for UID 1000, and
the client queried the registered system hash. The guard deliberately
restarted the VM after the heartbeat stopped.

A separate QEMU-only overlay tested SSH on loopback with a disposable
client key. The login ran Bash as luna, added a file to the store and
installed the bundled curl into a new Nix profile. No lab unit, extra
key or loopback SSH listener is part of the phone image.

## Two-part image checks on 2026-12-13

The private 64 MiB bootstrap SHA-256 was
`5288f05ec463bdb618e10399d3ff882ae3494aa1f57d883f69696f678ad5920a`.
The separate 217,165,319-byte payload SHA-256 was
`0506eba10217f1eb12bdb4ec96a35ab81d0db3940d11311297302a2acd48564b`.
The paired Mac did not send its private key to the builder or phone.

QEMU read the matching package via the FIFO, verified it, ran activation
and adopted the running UI. The daemon check and multi-user target passed
before the simulated UI stopped its heartbeat and the guard restarted
the VM. A second isolated VM used a disposable key to test the upload
command over loopback. A deliberately invalid upload was rejected before
extraction. The host packer also rejected a different build's package.

## Pixel result on 2026-12-13

The owner confirmed **Awaiting upload** and enabled SSH over Wi-Fi.
The Mac sent the matching payload on the pinned connection. Early login
attempts were refused during activation. Within 26 seconds of transfer
completion the paired SSH login reached NixOS 27.05.20261209.a349d4b
(Axolotl) on Google's 6.1.145 kernel. The registered system path and its
hash matched the emulator. Systemd was PID 1 and reported running, with
the UI, Nix daemon, startup check and multi-user target active and no
failed units. The root was rootfs. No ext4 or f2fs mounts appeared.

As the unprivileged user luna, the Mac requested the pinned aarch64-linux
store path for GNU Hello 2.12.3. The Nix daemon fetched it from
cache.nixos.org. `nix store verify --sigs-needed 1` passed. Adding it to
the RAM profile made `hello` available on subsequent SSH logins. The
system still reported running after three minutes. The UI continued to
provide SSH and battery samples. Touch after the transition was not
independently checked.

On the paired Mac use `ssh-pixel-full` for this session. Its host pin
is separate from the installed system's `ssh-pixel`. Power → Restart
phone → Confirm restart ends the RAM session. The installed stage 1
system and its saved files were left in place. There was no flash,
slot acknowledgment or repartitioning. The two-part system has no
automatic boot from local storage, persistent profile or Tailscale
service. The [local stage 2 build](permanent.md) covers persistence and recovery.
