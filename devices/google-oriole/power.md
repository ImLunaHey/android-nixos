# Oriole battery and wired power

The [NixOS interface](interface.md) shows battery percentage and current
direction in the top left. Tap that label or the Battery button to see
the input state, cell voltage, temperature, instantaneous current and
gauge average. Positive current on this page flows into the battery.
Android's raw `maxfg/current_now` uses the opposite sign. Android also
smooths the displayed percentage. The raw gauge can differ by a point.

## What the monitor measures

The [monitor](power.h) checks the device tree, bus, addresses, expected
sense resistance and driver ownership before using the stock I2C adapter.
It opens temporary read-only descriptors and removes the device node.
Only specific SMBus read commands are used. A read sends the register
selector, then receives the result. No register values are written.
There is no address scan or forced claim of a bound device.

The M5 gauge provides reported state of charge, cell voltage, temperature,
instantaneous and averaged current and the charge accumulator. Wired input
requires the MAX77759 CHGIN_OK and CHGIN_STS bits. The UI requires three
consecutive samples of at least 20 mA flowing in, an active charging phase
and a valid wired input before showing Charging. The threshold filters
noise near zero. These display checks do not implement charging policy.

References for this device include Google's
[M5 gauge map](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max_m5_reg.h),
[conversion helpers](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/maxfg_common.h),
[battery driver](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max1720x_battery.c#473),
[charger state logic](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max77759_charger.c#2070)
and [charger register definitions](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max77759_A1_regs.h#1379).

## Checking for sustained charge

The [first installed pair](combined.md) reports a short current streak.
The revised source also displays the controller phase, whether Google’s
[charger driver](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max77759_charger.c#2089)
would report the input as limited, and a separate battery gain check.
It uses the same read-only register set. The [installed networking
update](network.md) includes this revised monitor.

- **Charging** requires three or more positive samples spanning at
  least two seconds, valid wired input and an active charging phase.
- **Battery gain confirmed** requires at least 30 seconds of continuous
  inflow at 20 mA or more, a gauge average of at least +20 mA and two
  separate increases of the [QH charge counter](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max1720x_battery.c#1241).
  An increase must have occurred within the last three minutes.
  The counter is used for direction only. Its conversion factor depends
  on the [gauge task period](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max_m5.c#450).
- Loss of wired input, a noncharging phase, weak or negative current,
  a gap over 2.5 seconds, a counter reversal or a jump over four counts
  restarts the check. Elapsed time includes suspend. These conservative
  display thresholds can miss slow or intermittent charging.
- **Charge cycle ended** means the controller reports Done. It does
  not establish a specific state of charge. The hardware may power the
  phone with very little change in cell current.

To check the installed build, record percentage, temperature, status
and both signed currents while unplugged, then reconnect the same cable.
Check again after the average settles and look for increasing percentage
over time. A single positive current or voltage increase is inconclusive.
Avoid unattended testing. If the phone gets too hot, follow
[Google’s cooling guidance](https://support.google.com/pixelphone/answer/3333708?hl=en).
Do not assume Android thermal management is running under NixOS.

## Sampling the installed monitor from the Mac

With [paired SSH](network.md#connecting-to-the-installed-build) enabled,
run `python3 devices/google-oriole/read-power.py` from the project root.
It reads uptime and filters existing battery records on the phone through
the unprivileged shell. It does not open an I2C device or change power
settings. The current build has no kernel power supply entries. Its UI
samples about once per second and logs one record per 60 samples.
If kernel log access is restricted or samples become stale, use Battery
on the phone. Do not relax kernel permissions.

The host looks for three successive wired readings roughly a minute
apart with active charging, net and average current at least +20 mA,
temperature in range and two positive QH steps. It checks only the
last three records. It cannot see the current between samples or
determine the charge rate at the USB port. The on-screen battery gain
indicator independently checks the higher-frequency readings.

## Test boundaries

Use the [recovery and power checks](../../docs/recovery.md) before testing.
The early RAM test lasted 26 seconds. The live and installed builds
keep sampling while awake, including during display sleep. Full system
suspend pauses sampling. No USB power role negotiation,
charging setpoint changes, firmware update, EEPROM access or charger
driver initialization is requested by this monitor. The stock bootloader
and hardware determine the initial power state. Any read failure clears
the values and stops sampling for this session. QEMU checks service startup
and restart only. It cannot establish electrical behaviour on the Pixel.

The [reference MAX77759 probe](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max77759_charger.c#3282)
disables the fast-charge safety timer and configures thermal monitoring
according to board properties. Loading it alone would change protections
without the rest of the power management stack. The monitor leaves it,
the MAX20339 input switch driver and the Type-C policy drivers unloaded.
The generic I2C reader refuses to claim addresses owned by other drivers.
Future integration with kernel power-supply drivers must retire this reader
before those drivers take control.

The Nix build checks simulated charging, idle, discharging, suspended and
failed samples. For the merged board checks, run
`sh devices/google-oriole/check-power.sh /path/to/check-interface /path/to/oriole.dtb`
with a locally built copy of the test executable, fdtget and Python 3.
The script works on copies of a few device-tree properties and rejects
changes to the bus, gauge, current-sense resistance or charger address.

## First hardware run, 2026-12-12

At the start of this 26-second session Android had reported 100% and
Fastboot 99%. The Battery page registered a tap. All 24 samples showed
the wired input online. The gauge reported 99.75–99.77%, 4338–4366 mV
and 28.8–28.9 °C. During the first 12 samples the controller reported
top-off while the cell supplied 204–232 mA. The controller then reported
done and net battery current stayed within 4 mA of zero. The charge
accumulator stayed unchanged. This verifies monitoring and wired input
detection. It does not demonstrate a net gain in charge.

At 11.77 seconds, the deferred Exynos DWC3 probe could not obtain an
external connector provider. Its cleanup emitted clock warnings and a
runtime power management usage count underflow. The ordinary restart
still completed. The revised monitor checks both USB devices are unbound
and uses the [platform bus driver override](https://android.googlesource.com/kernel/common/+/refs/heads/android14-6.1/drivers/base/platform.c#1336)
to keep them unbound for this boot before adding the I2C bus. This sets
two volatile driver matching strings. It does not unbind a live driver,
program the charger or persist into Android.

| First run | SHA-256 |
| --- | --- |
| Generic ramdisk with stock touch module | `95f8226f7a520ad86449afa80c5d3b993dcff85ad8e96f512d3138997ba63e0c` |
| Temporary boot image | `ac16ad2155faedee5e40e2a61659adff2782dfc30617515031b3518135b71354` |

During the [Wi-Fi discovery test](wifi.md) the revised monitor held
the USB controller and PHY unbound and collected 24 battery samples.
The previous DWC3 warnings did not recur in the captured session.
The lower-charge test followed on the installed networking build.

## Installed wired input test, 2026-12-13

On the [installed pair](combined.md) the owner observed these readings
with the existing Battery page. Fastboot had reported 100% immediately
before this boot. The page reports cell current after the phone’s load.
It does not report current drawn from the Mac.

| Observation | Wired input | Net current | Gauge average |
| --- | --- | ---: | ---: |
| Connected, 4330 mV, 33 °C | Online | +2 mA | 0 mA |
| Cable disconnected | Offline | −351 mA | −264 mA |
| Immediately after reconnect | Not recorded | +64 mA | −50 mA |
| After display sleep, 96%, 4329 mV, 31.6 °C | Online | −2 mA | 0 mA |

The monitor detected the disconnect. The sign change on reconnect shows
a brief inflow. The later wired reading was close to zero. The starting
percentage and charger phase were not recorded on the Battery page, so
the earlier Fastboot percentage cannot establish the change. Sustained
charging was still unverified at that point. The owner paused the lower-charge test.
No phone writes, reboot, power configuration or driver changes were
made for this check.

The revised monitor passed the live, installed acknowledgment, timed,
RAM persistence and acknowledgment trial builds. Tests cover a lagging
negative average, flat QH, a counter jump, signed wraparound, unplug,
reconnect and a sampling gap. The board check passed on the merged
Oriole tree and rejected all five altered inputs. In stock-kernel QEMU
the live build resumed after 8.047 seconds, passed the 50-second guard
check and restarted after the deliberate heartbeat timeout.

## Overnight discharge on the installed networking build

On 2026-12-13 the [installed update](network.md) recorded a brief
top-off at 96.21% after reconnecting the Mac cable. The controller
reported Done on the next sample. QH stayed at 2184 throughout those
two samples, so that test did not verify sustained battery gain.

After the owner unplugged the phone again, the final evening sample
at 1,334.36 seconds of uptime showed 95.35%, 28.3 °C and QH 2167.
The first morning check via SSH found the phone still up. Its latest
sample at 27,790.64 seconds showed 73.27%, 19.2 °C and QH 1742 with
the cable offline. The drop was 22.08 percentage points in 7 hours
21 minutes, about 3.0 points per hour. These are endpoint readings.
The Mac stopped monitoring overnight and the phone retained only the
last hour of detailed samples. This was not a deep-sleep test.

## Wired charging verified on 2026-12-13

The owner reconnected the same Mac USB port while NixOS was running.
The paired SSH account read the existing monitor samples. All three
connected readings reported wired input, constant voltage and active
charging. Current is signed at the cell. QH is in raw counter units.

| Uptime (s) | Input | Gauge | Voltage | Temperature | Net | Average | QH |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 27790.64 | Offline | 73.27% | 4036 mV | 19.2 °C | −109 mA | −115 mA | 1742 |
| 27851.62 | Online | 73.40% | 4297 mV | 20.1 °C | +1548 mA | +1227 mA | 1745 |
| 27912.30 | Online | 73.98% | 4300 mV | 20.8 °C | +1369 mA | +1382 mA | 1758 |
| 27972.78 | Online | 74.54% | 4304 mV | 20.9 °C | +1292 mA | +1299 mA | 1769 |

The [host check](read-power.py) passed. QH rose twice and the gauge
gained 1.14 percentage points over 121 seconds between the first and
third connected samples. This verifies net battery gain on this setup
with the existing hardware configuration. No charge settings changed.
The test did not cover full-cycle termination, thermal protection,
other power sources, charging during suspend or low-battery shutdown.
