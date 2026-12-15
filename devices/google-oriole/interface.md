# NixOS touch interface for Pixel 6

This RAM session runs NixOS stage 1 on the stock Oriole kernel. NixOS
generates one systemd service for the interface. It stays in the initramfs
for the whole session. There is no switch to a persistent root, login shell,
Android userspace or charging service. The optional
[discovery](wifi.md) and [connection](wifi-join.md) builds start a wireless
manager.

## Using the interface

- **Sketch** supports multiple fingers, four ink colours and Clear. Drawing
  survives a trip to Home and disappears when the phone restarts.
- **Stopwatch** has Start, Pause, Resume and Reset. It keeps time when you
  return Home and open a different page.
- **System** shows the boot environment, service manager, running kernel
  version, panel dimensions, detected memory and uptime.
- **[Battery](power.md)** displays power flow, temperature, voltage and
  the state of the wired input. Tap the battery label at the top left
  from any page to open it.

The [live RAM build](live.md) has a Power menu and no countdown.
In the timed builds the countdown shows the planned restart request at 26 seconds of kernel
uptime (30 seconds in the connection build). Android takes additional time to start. The independent 45-second
timer is a fallback for a stalled service. It cannot recover a hung kernel.

## Host build

On ARM64 Linux with flakes enabled, run this from the repository root.

```sh
nix build .#oriole-interface -o result-interface
```

The [NixOS module](interface.nix) builds a static renderer, runs the
[interaction tests](check-interface.c), and assembles an uncompressed
newc archive containing systemd, its executor, required libraries, the
generated service unit, NixOS release metadata and the interface. Font
coverage is printable ASCII using DejaVu Sans rasterized at build time.

Follow the [recovery requirements](../../docs/recovery.md). Work in a
private directory outside the repository with `repo` set to the absolute
project path. Obtain the exact [stock touch module](touch.md#host-build-and-checks)
from the verified CP1A.260305.018 image. With Python 3, cpio and LZ4 available,
run the following to create the generic ramdisk.

```sh
umask 077
python3 "$repo/devices/google-oriole/pack-interface.py" \
  "$repo/result-interface/initrd" ftm5.ko packed.lz4
```

Use `packed.lz4` in the [stock-kernel packaging checks](handoff.md).
For QEMU only, prepend the verified vendor ramdisk to this file. The
vendor archive uses legacy LZ4. Mixing it with a zstd stream produced a
decoding failure in QEMU and ran the vendor init instead. Check for the
NixOS service marker and ordinary restart in the console before any device
trial. A successful QEMU exit status alone is insufficient.

## How it starts

The stock kernel lacks devtmpfs. The [bootstrap](bootstrap.h) sets up a
temporary `/dev` with explicit character devices, starts the restart timer,
checks the board and prepares the restart driver. It then replaces itself
with NixOS systemd as PID 1. The service checks the manager and NixOS
release before opening the [display](display.md) and [touchscreen](touch.md).
There is no udev coldplug or automatic module loader. The UI runs with
privileges for this short hardware test. It provides no command input.

## Pixel 6 test on 2026-12-12

The final image passed a stock-kernel QEMU boot with systemd and a normal
restart. In a separate QEMU build, omitting libmount stalled systemd and
the independent timer successfully requested a restart. The final build
includes libmount. On the physical Pixel the owner saw the home screen
and confirmed that taps worked.

| Kernel uptime | Previous console |
| ---: | --- |
| 1.438 s | systemd 262.2 running as PID 1 |
| 1.487 s | The service verified NixOS and its parent process |
| 1.765 s | Home screen active at 1080 × 2400, 60 Hz |
| 2.781 s | The FTM5 driver explicitly skipped its firmware update |
| 26.056 s | All three pages opened, five strokes and one stopwatch action |
| 26.059 s | Provider check passed and the service requested an ordinary restart |
| 26.191 s | The Pixel restart handler requested a SoC reset |

The service logs counters only. It does not save the drawing or gesture
coordinates. Both QEMU and the phone reported unavailable kmod support and
a missing `/usr` mount point. This image loads specific drivers directly
and uses Nix store paths. Both warnings were nonfatal. See the
[return to Android](inspection.md#nixos-interface-test-2026-12-12).

| Artifact | SHA-256 |
| --- | --- |
| NixOS stage-1 archive | `a4180249ae3a0497c29c57cd99c73cd1f9ad714b318eff27afa8dc2354a30632` |
| 7,190,851-byte private ramdisk | `47a2d8b3ca99b0de55be4d205b612740e117f9b8be47ea89de32ea1668a57d53` |
| 64 MiB unsigned temporary image | `fd341276fc32e7d7d9015a3a250116ecc7652e75c54e3d826304011189e9aa15` |
