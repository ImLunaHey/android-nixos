# Full NixOS from internal storage on oriole

This build targets the inspected Pixel 6 GB7N6 running the Google
CP1A.260305.018 firmware. Normal boot uses Google's 6.1.145 kernel
and NixOS stage 2. No upload, network or Android userspace is needed.
Keep the [verified stock kit](stock-recovery.md) off-device and follow
the [combined restore plan](combined.md#recovery-plan-for-this-pair).
Restoring Android erases NixOS. Recovery with both partitions changed
has not been rehearsed. Never assume B works or relock the bootloader.

## What persists

The original userdata partition holds unencrypted ext4. It contains the
system closure, Nix database, profiles, the writable login home
(`/home/luna/work`), machine ID and Sketch data. Other root directories
are RAM-backed, including ordinary service state under /var. Wi-Fi
credentials and the SSH enable switch reset on reboot. Use the paired
Mac helper `ssh-pixel` after starting SSH on Wi-Fi. It connects as luna
without root or sudo. Keep sensitive data off this unlocked phone.

The store accepts signed cache substitutes. The stock kernel lacks
features for the Nix build sandbox, so local jobs are disabled.
The personal config adds [signed SSH switches](#signed-system-switches)
to the permanent build. The standalone build has no activation service. Don't garbage collect the early bootstrap's
dependencies or overwrite the volume with a different system archive.

## Build and verification

- Build `.#oriole-local-entry` and `.#oriole-permanent` on ARM64 Linux.
  A personal NixOS module can extend `nixosConfigurations.oriole-permanent`
  with `extendModules`. Build its `config.system.build.oriolePermanent`.
  The separate nixos-configs checkout provides `phones/oriole/default.nix`,
  `scripts/build-oriole` and `scripts/oriole-packages`.
- [pack-permanent.py](pack-permanent.py) checks the bootstrap, selector,
  device binding and seed digest. Assemble the private boot image
  following the [installed build rules](slot-success.md#offline-opt-in-build).
  The early archive contains private pairing material and drivers.
  Never publish the private images, identifiers, logs or keys.
- [build-state.sh](build-state.sh) in permanent mode binds the full boot
  digest to a new volume with the UUID embedded in the bootstrap. It
  checks filesystem geometry and the seed after sparse round-trip.
  The fixed-size variant omits online resize reservations to keep
  the single transfer within the bootloader limit. Monitor both free space and `df -i /nix`.
- [check-permanent.sh](check-permanent.sh) runs the private pair under
  QEMU using a synthetic slot record and emulated NVMe. It exercises two
  boots, a wrong UUID and the recovery selector. It cannot establish
  physical recovery. [plan-install.py](plan-install.py) only reviews
  a recorded snapshot and artifacts. Every device write requires
  fresh authorization and live checks per [recovery.md](../../docs/recovery.md).

The UI checks the phone, slot, volume and full boot digest before
releasing PID 1. First boot verifies the compressed seed, expands it
to a staging directory, generates a machine ID and renames the result.
Interrupted staging stops startup for investigation. Subsequent boots
use the installed tree. The seed hash does not protect an already
installed store against physical tampering. The UI waits for the
unprivileged Nix daemon check before offering the manual acknowledgment.
Keep USB power connected, wait for **NixOS stage 2** in System and follow
the [combined first-boot checks](combined.md#installation-checks).
Use the UI to restart after stopping SSH and finishing package operations.

## Offline checks on 2026-12-13

Before the switch module was added, both builds produced identical bytes.
The final QEMU run reached multi-user mode twice. It verified the same
machine ID, home file, curl profile, drawing and ink after restart.
The synthetic slot changed one bit on boot one and remained successful
on boot two. Both filesystems passed the offline check after shutdown.
A different volume UUID stopped startup before mount. The recovery
test reached the vendor init process. None of these tests wrote to the Pixel.

| Artifact | SHA-256 |
| --- | --- |
| Public initrd | `66f2b3a4a3bd3842c37ce9d05862530d527ef42059cddcc4496ed0d0991327b8` |
| Compressed seed | `8a26f9e344ee825942ab385a1cd4258a757f4655d07833ed26d4b80bda7b9b84` |
| Private boot image | `60e6ef1819151aa1d58bcfcdead332729b740e8b0e3d4d205654d5000009d042` |
| Fresh sparse userdata | `ab471d6adbf7e401dc35d4eef1fd43656bbb926a527315334ae3eec9638ed9c6` |

## Signed system switches

The newer personal build in nixos-configs imports `phones/oriole/switch.nix`.
The Mac holds an independent Ed25519 signing key. Pass only the public
file to `pack-permanent.py --deploy-public` when creating the private
bootstrap. Neither the phone host key nor the SSH login key is accepted
as a deployment key. Anyone with signing access and SSH access can run
code as root. Never copy private signing keys into the build or store.

The ordinary user invokes a socket client over the existing opt-in SSH
connection. A root service verifies a fresh signed challenge and export
digest before importing the closure. It checks compatibility with the
current bootstrap and runs `nixos-rebuild switch --store-path`. Logind
supplies session enumeration. It ignores power keys and idle events.
The phone UI and hardware watchdog remain running through activation.

The selector follows a checked system path from the private volume only
on the NixOS route. The previous generation and original seed remain
available. A boot marker is written before starting a selected system
and cleared by the healthy service. An interrupted switched boot selects
the original seed on the following attempt. This fallback cannot fix
damaged firmware, a broken filesystem or failure of the seed itself.

### Offline switch rehearsal

Use an isolated directory. Run `switch-lab.py --init` for a disposable key.
Create a separate test pair using lab-sign.pub instead of a real deployment
key. With the running closure list in known, use the host's export.sh to
build a test variant adding /etc/oriole-switch-test with text activated.
Place its target and bundle files next to the test signer. Run
`switch-lab.py --host PATH_TO_PHONES_ORIOLE` and then
`check-permanent.sh PRIVATE_TEST_DIRECTORY --switch` on Linux.
The extra initramfs stream holds the test private key and a script that
runs only on the synthetic NVMe board. Never flash a test pair or overlay.
Repeat the ordinary emulator check separately on the actual candidate.

## Signed switch candidate on 2026-12-13

The Mac generated a distinct deployment key outside the checkouts.
Two QEMU runs used the same public system. The test overlay run rejected
a signature from the ordinary login key, then accepted the signed 55,632
byte export. A fresh login read the changed /etc file. Boot two selected
the new system, and SSH rollback restored the initial generation.
The previous build without logind had reported status 4 even when the
activation changed /etc. The final build enables session enumeration and
keeps the phone power-button policy. Both the lab pair and the separate
device candidate passed UUID rejection, filesystem and vendor routing
checks. The device candidate contained no test overlay or test signer.

The owner approved a fresh volume, one boot_a write, one slot A
acknowledgment and one Fastboot request. Files were disposable and no
personal backup was made. The Mac verified the Google archives, stock
boot and tools. Physical Fastboot reported 88% charge and both slots
successful. A read of super preceded each Fastboot write. Userdata was
written once, the slot flags stayed unchanged, and boot_a was written
once. A became pending with three tries. The owner saw stage 2, marked
A successful once and returned to Fastboot. At 11:31 UTC the host
confirmed bootonce-bootloader, successful A with two tries and successful
B with one, then restarted from internal storage. Both exceptions are
spent. The hardware restore with both partitions replaced is untested.

| Artifact | SHA-256 |
| --- | --- |
| Public initrd | `d91d99c9f1557f158c91ced9c5d83674c8dc2cc9930d0dce670757ab7250f65a` |
| Compressed seed | `f0d18d62fb300a892317ace427e82aa7d7c030eec4135aea971551cdd3c98df0` |
| Private boot image | `d50a0718b059333a43a42f954f84988b6a2e600bd1155ab52f710ee2680b88b0` |
| Fresh sparse userdata | `bc3b3c718704c0d01138dd40483e306f2424b44ca46e82921ce887732d0c24e9` |

## Pixel SSH switch and rollback on 2026-12-13

The owner confirmed successful A, stage 2 and SSH on boot two. A paired
non-root login verified NixOS 27.05.20261209.a349d4b, Google Linux 6.1.145,
a persistent Nix store and home, and a running system with no failed units.
A clean Mac build from the personal config reproduced the test target.
The Mac signed the same 55,632-byte store export used in the isolated test.
Only the disposable test configuration added /etc/oriole-switch-test.
The service ran nixos-rebuild switch. A fresh SSH login read the marker and
the new system profile. The boot ID had not changed.

After a normal UI restart the owner confirmed successful A and stage 2.
The boot ID had changed. The profile, running generation and test marker
matched the switched system. The Mac ran scripts/switch-oriole --rollback.
Another login confirmed the original profile and system path, the same
boot ID as before rollback and no test file. Systemd had zero failed units
at each checkpoint. No additional flash, slot change or acknowledgment
was needed. The physical switch used the prebuilt test export through
send.py. The full --apply wrapper was exercised with an SSH stub.
Failure recovery from an interrupted physical switch remains untested.

### Tailscale, 2026-12-13

A signed live switch enabled the persistent Tailscale service. The Pixel
reported Running, no health warnings, shields up, no DNS override, no
accepted subnet routes and Tailscale SSH off. The unprivileged paired
Wi-Fi login worked, the resolver checksum was unchanged and an outbound
TSMP ping reached an authorized tailnet peer. The state directory under
/nix/var had mode 0700 and owner root. Persistence across an actual
restart is a separate check. The identity is on unencrypted storage.

See [the configurable shell](shell/README.md) for the boot-only renderer
and the layout contract with the personal NixOS configuration.

The [physical shell update](shell/README.md#physical-installation-2026-12-13)
verified Tailscale login persistence across two normal boots after the
layout switch. The paired Wi-Fi SSH service still needs manual startup.

The [installed Wi-Fi update](shell/reconnect.md) adds one optional
saved WPA2 network. After explicitly saving a network, the phone can
join it before PIN unlock on subsequent successful boots. Local SSH
still starts off.
