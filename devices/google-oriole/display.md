# Pixel 6 native display test

The goal is a visible message before a shell or USB serial link is available.
The diagnostic runs a static Linux PID 1 built with Nix, the stock kernel and
matching vendor modules. It runs without Android userspace. The full NixOS
system, touch input, accelerated graphics and charging are separate work.

## Host checks

On ARM64 Linux with Nix flakes enabled, build the loose initramfs. The second
command needs a C compiler, pkg-config and libdrm development files.

```sh
nix build .#oriole-display -o result-display
sh devices/google-oriole/check-display.sh
```

Pass a merged Oriole DTB as the script's only argument to exercise board
checks with fdtget and Python 3. The script also changes a temporary copy of
the panel property to verify rejection. Other checks cover missing, duplicate
and wrong panel arguments, mode selection, padded rows, buffer bounds and
red/blue channel order.

For the [stock kernel QEMU test](handoff.md), concatenate the matching vendor
ramdisk and `result-display/initrd.lz4` in that order. On the virtual board
PID 1 checks module files and paints into RAM without loading phone drivers.
With the vendor ramdisk omitted it should report the missing first module
and request an ordinary restart. Neither test establishes physical output.

## Hardware scope

Follow the [recovery requirements](../../docs/recovery.md) and
[device inspection](inspection.md). This test is specific to the inspected
Oriole on CP1A.260305.018. A temporary boot still runs privileged drivers
that can change hardware state. The timer cannot recover a hung kernel.

The stock kernel lacks a simple display framebuffer. Android and the
bootloader identified a Samsung S6E3FC3 panel. The device tree contains
multiple possible panels, so the diagnostic requires the exact bootloader
selection before passing it to the Exynos driver. It checks driver bindings,
the system DMA heap and the DRM device number before opening card 0.

The display power domains depend on the USB PHY and DWC3 modules. PID 1
does not request MAX20339, Type-C negotiation, a charger driver or a USB
gadget. It does not mount phone storage or set brightness. The panel driver
manages its own initialization and power sequencing.

The [renderer](display.h) requires connected DSI-1, an advertised
1080 × 2400 mode at 60 Hz and a compatible primary plane. It draws
`PIXEL 6`, `LUNA`, `NATIVE LINUX` and three color bars into a linear buffer.
The kernel must accept a test-only atomic commit before the real commit.
PID 1 then checks which buffer the plane reports. Only a visual observation
confirms that the panel actually displayed the pattern.

The [timed ordinary restart](restart.md) runs even after a display probe
failure. A separate process requests a restart after 45 seconds if PID 1
stalls. Keep the previous console private with the recovery kit.

## Confirmed on the Pixel 6, 2026-12-12

The host checks and both QEMU cases passed. The 53 requested modules
were checked against the matching vendor ramdisk and its dependency list.
The v4 candidate used the unchanged [stock kernel](handoff.md) and a
generic ramdisk containing only `/init`. Unpacked payloads matched and
the AVB hash footer verified. The candidate was unsigned.

| Artifact | SHA-256 |
| --- | --- |
| 103,806-byte generic ramdisk | `f13357946c55b307ad0895d9215ea9c513ba237f860b7edc24b27da71fca2e9e` |
| 64 MiB temporary image | `f05420bde58bb3c1be101333f9e420357370420c02d2816ac436c35c28c17db5` |

Fastboot accepted one RAM boot at 22:24:14 UTC. The owner saw **LUNA**
with red, green and blue bars. The recovered console recorded these
events in seconds since kernel startup.

| Seconds | Event |
| ---: | --- |
| 0.315 | PID 1 checked the board. |
| 0.385 | The restart driver bound and the panel selection matched. |
| 0.551 | DRM reported DSI-1 connected at 1080 × 2400, 60 Hz. |
| 0.556 | The test-only commit passed. |
| 0.574 | The real commit completed and the primary plane reported the new framebuffer. |
| 20.790 | The GBMS placeholder appeared and PID 1 requested an ordinary restart. |
| 20.914 | The driver reported the panel off. |
| 20.921 | The Pixel restart handler requested a SoC reset. |

The driver logged `dsim handover. skip_init=1`. This verifies drawing on
the panel initialized by the bootloader. Cold panel initialization and
brightness changes remain untested. In a later [live RAM trial](inspection.md#display-sleep-trial-2026-12-12)
the owner confirmed that the side power button put the display to sleep
and woke it with touch working.
The kernel logged missing DSIM clock rates, TE2 GPIO and extra PHY, and
DECON 2 threshold parsing failures. These did not prevent the observed
frame on DECON 0. The loader's secondary DSIM probe failure and the
GBMS storage lookup returning −2 also occurred in the restart-only run.
Both reset records showed normal mode. See the [return checks](inspection.md#native-display-test-2026-12-12).
