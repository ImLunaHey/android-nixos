# Pixel 6 deep suspend investigation

The [live build](live.md#system-suspend) offers separate suspend-to-idle
and deep sleep controls. The earlier full platform sleep
trial ended in an [APM watchdog reset](inspection.md#manual-suspend-trial-2026-12-12).
Keep those images retired. Follow the [recovery requirements](../../docs/recovery.md).

## What the reset establishes

The RTC alarm was programmed, the other seven CPUs went offline and the
Exynos driver logged the pre-sleep counters. The firmware log then
reported a power-down error. There was no post-sleep counter report or
Linux resume. The faulting power-management watchdog is distinct from
the 30-second watchdog held by the interface. Keep both enabled.

The pin controller warning about missing retention data does not
establish a missing wake mask. The
[GS101 power-management driver](https://android.googlesource.com/kernel/google-modules/soc/gs/+/204078758737776959ecc85c527a00fd2cabb62f/drivers/soc/google/exynos-pm.c#156)
also writes the masks from the external interrupt array before the
platform transition. The two wake interrupts were separately observed
with suspend-to-idle. That test does not exercise firmware wake.

## Power domains

On this board the stock power-domain driver found 19 domains on at
probe. It can [defer actual shutdown](https://android.googlesource.com/kernel/google-modules/soc/gs/+/204078758737776959ecc85c527a00fd2cabb62f/drivers/soc/google/exynos-pd.c#222)
until consumers have bound. Its logical state alone cannot prove that
power has been removed. Stock Android binds the
[domain helper](https://android.googlesource.com/kernel/google-modules/soc/gs/+/204078758737776959ecc85c527a00fd2cabb62f/drivers/soc/google/exynos-pd-dbg.c#92)
to 19 clients. At probe the helper takes and releases one runtime PM
reference for each client. The earlier RAM image omitted that module.

## Core rehearsal

The dedicated `oriole-core-check` variant locks out interaction. It
rechecks the panel, power, watchdog and restart prerequisites. It excludes
the USB helper client before loading the stock driver and leaves the
USB PHY and controller unbound. The test reads the domain summary using
a read-only debugfs mount. No domain debug controls are written.

Linux [core test mode](https://android.googlesource.com/kernel/common/+/refs/heads/android14-6.1/kernel/power/suspend.c#462)
runs the device, CPU and syscore callbacks, waits five seconds and skips
the final firmware call. The [diagnostic](core-check.h) requires the
selected core mode to read back before the suspend request. It restores
normal mode on return and requests an ordinary restart. A successful
rehearsal cannot establish working deep sleep.

Build with `nix build .#oriole-core-check -o result-core` on aarch64-linux.
Use the private [live packaging procedure](live.md#host-build) with
`--core-check` added to `--join --live`. QEMU checks the selector and
restores it before exercising its PL031 suspend-to-idle test. It does
not exercise the physical power domains.

Domain bit positions follow the order of `domain_ids` in the
[shared power-domain checks](deep-sleep.h).
`known` records valid state_synced reads, `synced` records ones, `clients`
records bound helper clients, `seen` records recognized domains and
`logical-off` records the kernel's off states.

## 2026-12-13 results

The first rehearsal used the helper's normal matches except HSI0. The
stock module SHA-256 is
`17a738353664539de1c33050de21498ccc46466cf95a048d8de584a3d74a5637`.
The kernel reported all 19 states. The sync mask changed from `00000`
to `41cb0` and the logical off mask from `7fff8` to `7ffff`. The seven
synchronized domains were DPU, DISP, MFC, DNS, G3AA, IPP and TPU.
Four debug clients for disabled domains (AOC, BUS1, BUS2 and HSI2) did
not bind. Their absence agrees with the inspected stock driver list.
The core test took five seconds, returned without advancing either
firmware counter, and the Pixel restarted normally.

The second rehearsal temporarily assigns the helper to the additional
unbound consumers listed below. It checks the entire list, including
resolved device tree paths, compatible strings, driver absence and
empty override values. It never unbinds a device. Runtime PM handles the
request and the device's normal functional driver stays unloaded. The
helper does not provide graphics, imaging or codec functionality.
These nonstandard bindings are restricted to the RAM diagnostics and
the explicitly confirmed deep sleep action in the live interface.

| Platform device | DT compatible |
| --- | --- |
| 17100000.eh | google,eh |
| 1c500000.mali | arm,malit6xx |
| 1c700000.smfc | samsung,exynos8890-jpeg |
| 1a440000.lwis_csi, 1aa40000.lwis_pdp, 1a4e0000.lwis_votf | google,lwis-ioreg-device |
| 1cb00000.bigocean | google,bigocean |

The required masks are `7ffff` for known, seen and logical off,
`7fff7` for synced and helper clients and `7f` for the additional
consumers. HSI0 is intentionally excluded. These masks test Linux
accounting. The separate firmware counters are needed to establish
whether SoC and memory power transitions occurred.

All seven additional consumers bound on the second rehearsal. All 18
non-USB domains reported turn_off = 1 and the required masks held on
return. The five-second core test completed. See the
[device record](inspection.md#core-rehearsals-2026-12-13).

## Firmware trial

The separate `oriole-deep-test` build uses the same prerequisites.
Packaging requires `--deep-test` alongside `--live --join`. The core
and firmware options are mutually exclusive. This diagnostic runs
automatically on the Pixel. It verifies that the test mode is off,
checks `s2idle [deep]`, arms an eight-second wake alarm and requests
`mem` once. It reads the
[FlexPMU sleep counters](https://android.googlesource.com/kernel/google-modules/soc/gs/+/204078758737776959ecc85c527a00fd2cabb62f/drivers/soc/google/acpm/acpm_flexpmu_dbg.c#334)
before and after. Kernel success, SoC sequence and MIF sequence must
each advance by one, with no increase in early wakeups. The service
then requests an ordinary restart. A firmware hang may prevent that.
QEMU checks the selector and the s2idle path only.

The [one-shot trial](inspection.md#deep-sleep-with-synchronized-domains-2026-12-13)
confirmed deep suspend on the phone. The RTC woke the system after
7.172 seconds. Both firmware counters advanced and no early wake was
recorded. The synchronization change and the successful trial are
correlated. These results do not isolate a single responsible device.

The live Power menu uses the same [domain checks and firmware counters](deep-sleep.h)
and restores the panel on return. Only explicit confirmation requests
deep sleep. The side button and idle timeout retain display-only sleep.
In the [interactive trial](inspection.md#interactive-deep-sleep-trial-2026-12-13),
the owner confirmed automatic wake, the on-screen verification message
and working touch after about 7–8 seconds. Longer sleep, charging,
battery savings and operation with active Wi-Fi remain unverified.
