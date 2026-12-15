# Pixel 6 live RAM session

`oriole-live` runs the native [NixOS stage-1 interface](interface.md) on
the stock Pixel kernel with systemd as PID 1. The session has no fixed end.
It starts at Home and keeps everything in RAM. A restart clears drawings,
network settings and all other session state. The phone then boots the
OS installed on its active slot. On the project Pixel this is NixOS.

## Using it

- **System** shows kernel uptime. The dot on **Power** changes from peach
  to mint once the restart checks pass, normally after 22 seconds.
- **Power → Restart phone → Confirm restart** ends the RAM session.
  Confirmation is available after the startup checks finish.
- Once the dot is mint, briefly press the **side power button** to put the
  display to sleep. Press it again to wake the same session. You can also
  use **Power → Sleep display** or leave the phone idle for 60 seconds.
  If the wake key cannot be verified, display sleep is disabled.
- **Power → Suspend to idle → Confirm suspend** starts a separate
  [system suspend trial](#system-suspend). Keep USB connected and run
  this before opening Wi-Fi. Wait for the display to return and read
  the result under the suspend button.
- **Power → Deep sleep → Confirm deep sleep** requests one experimental
  firmware sleep. Leave USB connected, keep Wi-Fi closed and wait for
  the eight-second alarm. Look for **Deep sleep verified** and the elapsed
  time. A failed check can restart the phone and clear RAM.
- Use the side button as the primary wake control. The stock touchscreen
  can suspend with the display. If it still reports a wake gesture, the
  interface consumes that gesture to avoid pressing a button underneath.
- **Power off** is offered only when the wired input reads offline
  and the expected power-key node is present. It requires confirmation
  and a fresh power reading. The [stock driver](https://android.googlesource.com/kernel/google-modules/power/reset/+/ae088532b5e965536723b6b649b42a5b90717287/pixel-gs101-reboot.c#61)
  handles the request. Physical shutdown is unverified.
- **Wi-Fi** starts the radio on demand. This build is for use in the UK.
  The same [GB checks](wifi.md#uk-discovery) and [one WPA2 connection](wifi-join.md)
  apply. The client disconnects before lease expiry instead of renewing.
  The live session itself continues.

Keep early sessions supervised. Charging and sustained thermal operation
are unverified. The battery monitor only reads the fuel gauge and wired
charger state. It does not measure every component or control charging.
On an unresponsive Pixel, see [Google's forced restart instructions](https://support.google.com/pixelphone/answer/6377386).
Read [recovery requirements](../../docs/recovery.md) before further device work.

## Display sleep

A [physical wake fault](display-wake-reset.md) on the installed Pixel caused
an emergency reboot after a successful DRM state readback. A completed
wake needs evidence that the display finished a frame. The
[display patch](wake/display.patch) applies to new stage-1 live builds
and the separately packaged shell. The original stage-2 seed stays
unchanged to preserve its deployment identity.

The [display controls](panel-sleep.h) verify the GPIO input path, device
number, driver name and `KEY_POWER` capability. A press and release toggle
the display. Repeats and stray releases are ignored.

The interface requests [DRM/KMS](https://docs.kernel.org/gpu/drm-kms.html)
output power changes through the CRTC's `ACTIVE` property. It tests each
atomic transaction before committing and reads back the active state,
mode, connector routing and primary framebuffer. Before deactivation it
flips an opaque black page while still active. The [frame check](wake/frame.h)
requires a new frame start and completion and both display devices back in
the active runtime power state. It repeats that check on the fresh frame
submitted with wake. The Pixel's DT maps frame start and done to GIC SPIs
338 and 337. The check matches hardware IDs 370 and 369 on the primary
DECON device across all online CPUs, independent of Linux IRQ numbering.

The UI clears stale contacts on release even when the launcher or PIN
page handles the event. A held finger masks the app immediately and
defers the panel change until release or a 15-second limit. At the limit
the system suspend request is cancelled and only the display turns off.
An ordinary contact or a wake key from the touchscreen is consumed on
wake. The stock FTS input device on this phone advertises BTN_TOUCH
without KEY_WAKEUP. Whether a real tap reaches Linux depends on the
driver continuing to report input while the panel is off.
If the driver rejects sleep and the display is still active, the interface
disables sleep for this session. An uncertain state or failed wake ends
the session through the restart path.

Only the display sleeps. The processor keeps running, including the battery
checks and watchdog. Controller state alone cannot confirm panel current,
power savings or charging.

## System suspend

The [manual suspend path](suspend.h) requires the live guard, working
display sleep, a verified GPIO wake source, online wired input, at least
80% battery and no Wi-Fi startup in this session. Normal idle and side
button sleep remain display-only. There is no automatic suspend loop.

After confirmation the service waits for finger release, switches off
the panel and checks the device tree and available
[Linux sleep modes](https://docs.kernel.org/admin-guide/pm/sleep-states.html).
**Suspend to idle** requests `freeze`. This freezes userspace and
suspends devices. The kernel takes its
[s2idle branch](https://android.googlesource.com/kernel/common/+/refs/heads/android14-6.1/kernel/power/suspend.c#446)
before the platform deep suspend sequence. The phone's `mem_sleep`
setting is unchanged.

**Deep sleep** requires `s2idle [deep]` and normal kernel test mode.
It uses the [verified power-domain preparation](deep-suspend.md)
and checks the bindings and domain masks on each request. The first
request assigns seven unused devices to the stock runtime power helper
for the rest of the RAM session. The USB client stays excluded. The
[deep path](deep-sleep.h) requests `mem` once and verifies the kernel
and both firmware counters before reporting a successful resume.
The older trials below predate this setup and must not be used.

Both paths load `rtc-s2mpg10`.
The [stock clock driver](https://android.googlesource.com/kernel/google-modules/soc/gs/+/204078758737776959ecc85c527a00fd2cabb62f/drivers/rtc/rtc-s2mpg10.c#705)
initialises the RTC and applies the stock PMIC reset settings. The UI
does not write PMIC registers directly.

The service verifies the driver bindings and wake flags, reads the
[wakeup counter](https://android.googlesource.com/kernel/common/+/refs/heads/android14-6.1/kernel/power/main.c#742)
and checks for queued input. It arms a one-shot
[`CLOCK_BOOTTIME_ALARM` timer](https://man7.org/linux/man-pages/man2/timerfd_create.2.html)
for eight seconds and writes back the counter before requesting suspend.
Pending wake events can abort entry. Closing the timer after return
cancels any remaining alarm. A failed attempt does not retry on its own.

The UI and battery monitoring pause while suspended. The software guard
uses monotonic time. An eight-second alarm leaves some margin under its
12-second deadline. The [stock watchdog](https://android.googlesource.com/kernel/google-modules/soc/gs/+/204078758737776959ecc85c527a00fd2cabb62f/drivers/watchdog/s3c2410_wdt.c#1564)
also receives a keepalive during suspend preparation.
The UI checks the watchdog and battery again before restoring the screen.
It reports elapsed time only when the kernel success count increases
by one and the blocking suspend call lasts at least 250 ms, measured
with `CLOCK_BOOTTIME`. This interval includes entry and resume. It does
not measure current draw or prove that every power domain switched off.

## Restart design

The separate [guard process](live.h) starts before systemd and retains
the 45-second startup fallback. The service keeps the original 15-second
minimum delay and checks for the GBMS provider record by 35 seconds.
It consumes the marker during startup while the kernel ring still holds
the message. A later manual exit uses that completed check.

Once armed, the guard expects fresh monotonic timestamps over a local
Unix socket. The UI sends them about once per second. A 12-second gap
triggers an ordinary restart. A hung kernel can prevent this mechanism
from running. Missing or invalid battery readings, a reported charger
fault, battery at or below 50%, or measured battery temperature below
5 °C or at least 40 °C also end the session. These are conservative
project cutoffs. They do not guarantee safe unattended use.

## Host build and validation

Use an aarch64-linux builder and the [private stock files](wifi.md#host-build).
From the repository root, build the public archive.

```sh
nix build .#oriole-live -o result-live
```

In the private input directory with `repo` set to the absolute project
path, explicitly select the live variant.

```sh
umask 077
python3 "$repo/devices/google-oriole/pack-interface.py" \
  "$repo/result-live/initrd" ftm5.ko packed.lz4 --wifi-dir . --join --live
```

Use the matching kernel and the [vendor ramdisk procedure](interface.md#host-build).
Pin the SHA-256 of `packed.lz4` used in the emulator. The historical
[handoff experiment](handoff.md) ends at a raw v4 image. For this Pixel
the final RAM package also needs the 64 MiB extent and AVB hash footer
used on the successful display trial. In a private directory, with
`AVBTOOL` pointing to the trusted Android avbtool.py, prepare a fresh file.

```sh
mkbootimg --header_version 4 --kernel kernel.lz4 --ramdisk packed.lz4 \
  --cmdline rdinit=/init --output live.img
python3 -B "$AVBTOOL" add_hash_footer --partition_size 67108864 \
  --partition_name boot --image live.img --hash_algorithm sha256 \
  --rollback_index 1772668800 \
  --salt 7925edd14ff9521304354b7f5776f440818564d1fb209662402cbac851badd81
python3 -B "$AVBTOOL" verify_image --image live.img
python3 -B "$repo/devices/google-oriole/verify-live.py" live.img \
  "$TESTED_RAMDISK_SHA256" "$AVBTOOL"
```

The [offline check](verify-live.py) rebuilds the footer on a copy and
prints the complete image digest. Check that digest again before use.
The footer is unsigned. This RAM package has no installed recovery
selector and must never be flashed.

The QEMU live test needs
a longer host timeout of 110 seconds. Only on the QEMU dummy board,
the service exercises suspend-to-idle using the PL031 alarm, then sends
heartbeats for 50 seconds and deliberately stops.
Require the NixOS service marker, `live guard armed`,
`QEMU s2idle and alarm resume passed`, `QEMU live guard
survived 50 seconds`, `live heartbeat timed out` and a normal restart.
Reject early exits, startup timeouts and kernel panics. The timed
interface, discovery and join images keep their original deadlines.

## Hardware watchdog

The first live image passed the emulated test but the physical Pixel
restarted with `CLUSTER0_NONCPU_WDTRESET`. The stock kernel has a separate
hardware timer which the UI process guard alone cannot service. On stock
Android we observed `gs_watchdogd`, the `s3c2410_wdt` module, a virtual
watchdog0 and the cluster-0 hardware at watchdog1.

The [revised live image](watchdog.h) checks both GS101 nodes, cluster
indices, 30-second device-tree timeouts and the multistage configuration.
It loads `s3c2410_wdt.ko` from the matching stock vendor ramdisk after
the GBMS check. The stock module initialises the timers. Opening the
physical Linux watchdog starts supervision. The app locates cluster 0 by
its platform path, allowing the assigned watchdog number to differ in
the smaller initramfs. It rejects a virtual watchdog. It checks driver
identity, keepalive support and a reported timeout of 30 seconds.

The [driver's keepalive routine](https://android.googlesource.com/kernel/google-modules/soc/gs/+/204078758737776959ecc85c527a00fd2cabb62f/drivers/watchdog/s3c2410_wdt.c#619)
also services the multistage watchdog. The service issues
[WDIOC_KEEPALIVE](https://docs.kernel.org/watchdog/watchdog-api.html)
only when the UI loop is progressing. It never requests a timeout change,
a disable operation or a magic close. A failed check ends the session.
The stock module SHA-256 in the verified vendor ramdisk is
`5056c390218a9419e297db98eb182135df10f4fb837fa7676c93f0215a9affc1`.
The emulator verifies the file is present. It cannot exercise Pixel
watchdog hardware.

## First physical trial on 2026-12-12

The original live image without the hardware driver is obsolete.
Do not use image `569d54d578c7fad7c8056122662039a7c1e6711fcc8f205e40e0107e4492470e`.
Its UI guard armed at 22.07 s and Wi-Fi returned results at 48.92 s.
The subsequent watchdog reset occurred without an ordinary restart request
or UI timeout message. See the [inspection record](inspection.md#live-ram-session-2026-12-12).

## Revised image on 2026-12-12

Host tests passed for watchdog identity, timeout and path selection,
screen blanking and wake, power menu confirmation, low battery and
temperature stops, and rejection of stale timestamps. The timed variants
still built with their own tests. On the revised image the QEMU guard
armed at 3.82 seconds and remained active at 54.09 seconds. After the
simulated stall the guard reported the missing heartbeat at 65.11 seconds
and the emulated kernel restarted.

| Artefact | SHA-256 |
| --- | --- |
| Public stage-1 cpio | `7ce8758de6ccefcd7938d4ddf7c9ee5c014193c10eea227461237ca2730c6979` |
| Private ramdisk | `b3ceec9a83e959a9bd145dd13918df81a20fdafbaabea1d062f1001ef4011fdf` |
| Temporary boot image | `e2dd5c8bdee88f0c9ca7620b0ea9e32ab91b1aee195eb4de702f81ddac84aa4b` |

On the [second physical trial](inspection.md#live-ram-session-2026-12-12)
the owner confirmed a responsive interface past 90 seconds of uptime.
The owner then returned to Android through the restart menu at 348 seconds.

## Display sleep image on 2026-12-12

Host tests covered power-key validation and event pairing, wake gestures,
repeated sleep and wake transitions, rejected commits and inconsistent
readback with a simulated DRM device. The five timed display, touch,
interface and Wi-Fi variants also built. In QEMU the guard armed at
4 seconds and restarted the emulated kernel at 65 seconds after a
deliberate heartbeat stall. QEMU does not exercise the Pixel panel.

On the [Pixel](inspection.md#display-sleep-trial-2026-12-12), the owner
confirmed a fully dark display both after a short power button press
and after the idle timeout. The side button woke the interface with
touch working in both cases.

| Artefact | SHA-256 |
| --- | --- |
| Public stage-1 cpio | `268d8303377169f3019e3c4c474249e3ff301140f34cfeaa9937043e37e0ad93` |
| Private ramdisk | `d3421c51e04d4acef5f88191e3509b3a053de8ec962d75392b2bcb8dae901fdb` |
| Temporary boot image | `a46f7086aaef006cb738d1d0e0569e979012b2b0b582fdae7f361cd141461d5e` |

## Manual suspend image on 2026-12-12

**Retired.** Both deep suspend images below are historical records only.
The second caused an APM watchdog reset. Use the current live build.

Host tests covered confirmation, loss of wired power, low charge, Wi-Fi
exclusion, cancellation, wake-key filtering and the elapsed sleep check.
All five timed variants built. QEMU verified module availability and
started the stage-1 service. The deliberate heartbeat stall resulted in
an ordinary restart at 64.66 seconds. QEMU does not exercise the physical
wake sources or the GS101 suspend path.

| Artefact | SHA-256 |
| --- | --- |
| Public stage-1 cpio | `599727b248f02f7187582be0b0bd0b58d99c7012a900f5da9f998b1765fcf747` |
| Private ramdisk | `d14c9cdad4503ec729f8b54011c2240f22fb405c7abde535a58c0927d3dfab17` |
| Temporary boot image | `0fd41a5fb5d070d76725a3c75398b307ee831c08f62050108cb45f4b90340082` |

This first image rejected the Pixel's list of available sleep states.
The revision checks for the complete `mem` token, independently verifies
the selected deep mode, and processes pending touch releases after
panel shutdown. It shows which check blocked a failed attempt.

| Revised artefact | SHA-256 |
| --- | --- |
| Public stage-1 cpio | `73a41620d25fa567521cc8e838fd76e3813941113433e8a22ba6c4a6adc3c1ee` |
| Private ramdisk | `e8f929515a0ebc056e66fdabe03a2476e231e4c7197340cb7896984cf51b4f76` |
| Temporary boot image | `c819219ccfbc8c119e0fabf2f36e20e42e96023e099a50eb86c37fbed4f2d494` |

## Suspend to idle image on 2026-12-13

The verified vendor ramdisk contains `rtc-s2mpg10.ko` with SHA-256
`949ef459c33384e09558a24794ce1dbd0baa94470066324f7166cd215504fa72`.
The ARM64 host tests and all five timed builds passed. In QEMU the stock
kernel entered s2idle and reported resume due to the PL031 RTC interrupt.
The service measured 8.029 seconds, observed the suspend success counter
advance, and continued for another 50 seconds. The deliberate heartbeat
stall triggered a normal restart at 72.93 seconds. The emulated RTC and
the Pixel RTC use different drivers.

On the [Pixel](inspection.md#suspend-to-idle-trial-2026-12-13), the owner
confirmed automatic wake after about 7–8 seconds and an early wake with
the side power button. The previous console measured 7.822 and 1.764
seconds respectively. Touch worked after
both resumes. Longer intervals and unplugged suspend remain untested.

| Artefact | SHA-256 |
| --- | --- |
| Public stage-1 cpio | `8cba0447585b4169e0440bc957a7f645e0b96cff5c6d68c819f06c17e15709db` |
| Private ramdisk | `2a97739629a8e4be5055ec1206fd23e9dc7c3cef81458ff3c46aea4c19db9cc6` |
| Temporary boot image | `31c84e93beca9ac20e410afd093c404724c254f331a952d9c52147b24eb351ab` |

## Interactive deep sleep image on 2026-12-13

The live build adds an explicit deep sleep action using the same checks
as the [one-shot test](deep-suspend.md). Host tests covered confirmation,
cancellation, loss of USB power, display-only sleep and rejection of
incomplete firmware evidence. The packer rejected all six mismatches
between live, core rehearsal and one-shot deep sleep modes.

In QEMU, the stage-1 service resumed from suspend to idle after 8.032
seconds. A deliberate heartbeat stall triggered a restart at 72.925
seconds. Only the physical Pixel can exercise the GS101 firmware path.

In the [Pixel trial](inspection.md#interactive-deep-sleep-trial-2026-12-13),
the owner saw **Deep sleep verified** after the screen woke automatically
in about 7–8 seconds. Touch worked on return.

| Artefact | SHA-256 |
| --- | --- |
| Public stage-1 cpio | `ce3c9512dd1ce62f05f9904d0b22bbd7b6689ffd15e38bfcf07d7a8c48e00e5d` |
| Private ramdisk | `ae3fd6ebe1725d7f6a771f955a713443e649ada3685073e084b5160b9565aa14` |
| Temporary boot image | `9486f28b272896ba996f9288373b8c2e7c18dae0fe17a9b94b4c9e86aefbf800` |
