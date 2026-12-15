# Pixel 6 inspection, 2026-12-12

One Google Pixel 6, SKU GB7N6, hardware revision MP1.0, reported product
`oriole` over USB. The Mac used Android platform tools 36.0.2-14143358.
No serial numbers or personal data are included.

Android 16 reported build `CP1A.260305.018` (14887507), security patch
2026-03-05 and kernel `6.1.145-android14-11-gfa1d6308d1fe-ab14691759`.
The battery read 100% at 25.1 °C initially and 100% at 26.8 °C after reboot.
These readings only cover Android.

## Physical recovery entry before the OTA

From power off, hold Volume Down and Power until Fastboot Mode appears,
then release both buttons. See [Google's button instructions](https://support.google.com/pixelphone/answer/16493042)
and stop at Fastboot Mode. The owner entered this mode and the Mac detected
bootloader Fastboot (`is-userspace=no`). Choosing Start returned the phone
to Android. ADB confirmed boot completion on slot B with the same build,
green verified boot and a locked bootloader. No partition writes, slot changes
or bootloader changes were requested.

Fastboot reported bootloader `slider-16.4-14548185`, locked and secure,
two slots, snapshot update status `none` and max download size 0x0f900000
(249 MiB). Both slots reported 64 MiB each for boot and vendor_boot, 16 MiB
for dtbo and 64 KiB for vbmeta. Recheck all values before any future use.

| Slot | Current | Successful | Unbootable | Retry count |
| --- | --- | --- | --- | --- |
| A | No | Yes | **Yes** | 2 |
| B | Yes | Yes | No | 1 |

Two reads confirmed the initial flags. No manual slot switch was attempted.
The [A/B documentation](https://source.android.com/docs/core/ota/ab) only
considers the success flag meaningful for a bootable slot. The cause of the
flag and the inactive bootloader version are unknown.

## Full OTA rehearsal, 2026-12-12

The [stock kit](stock-recovery.md) passed its checks. With owner authorization,
Mac platform tools 37.0.4 entered stock recovery using `adb reboot sideload`
and sent the matching full OTA. Recovery reported verification result 0 and
installation status 0. The phone completed boot on A. Update engine reported
successful cleanup with no snapshot to merge. Bootloader Fastboot then reported
the following state with no pending snapshot update.

| Slot | Current | Successful | Unbootable | Retry count |
| --- | --- | --- | --- | --- |
| A | Yes | Yes | No | 2 |
| B | No | Yes | No | 1 |

Android completed a second boot on A. Both boots retained the expected
fingerprint, radio, bootloader, locked state and green verified boot.
USB ADB worked and Android reported charging at 100%. Wi-Fi was enabled
but disconnected and no SIM was present. Network service was untested.

This demonstrates a same-build reinstall through intact stock recovery.
Slot B was not booted again. The factory route and recovery after modifying
boot images remain untested. Follow the [recovery requirements](../../docs/recovery.md)
before any experimental device writes.

## Unlock and temporary boot, 2026-12-12

After the owner enabled OEM unlocking, Fastboot reported unlock ability 1.
The owner authorized unlocking and erasure. The stock kit passed verification
again. The Pixel reported 100% charge before entering Fastboot. The ordinary
unlock changed `unlocked` to `yes`. The device must be treated as wiped.
There was no personal backup. Leave the bootloader unlocked during development.

The [first temporary diagnostic](handoff.md) returned to Fastboot. The host
verified the same device, bootloader and radio. Slot A remained current. Both
slots were marked successful and bootable with unchanged retry counts and no
snapshot update. Battery charge was 99%. After a normal reboot, the owner
confirmed the stock Android Welcome screen. USB debugging was unavailable
after the reset, so the build and runtime properties were not rechecked.
No experimental partition flash, manual slot switch or relock was performed.

## USB diagnostic, 2026-12-12

The owner confirmed Android was back on screen after the two
[USB diagnostic attempts](usb.md). Neither produced the expected USB signal.
The same Pixel reconnected. No experimental image was flashed.

After setup and USB debugging authorization, ADB confirmed boot completion on
slot A with the same build, unlocked bootloader, orange verified boot state
and 100% battery. The boot reason was `watchdog,apc,early`. The previous
console was readable directly at `/sys/fs/pstore/console-ramoops-0` even
though listing the directory failed. See the [redacted findings](usb.md#previous-boot-console).
The original log is private and stored outside the repository.

## Restart-only test, 2026-12-12

Both recovery archives and the platform tools passed verification. Before
the [restart-only RAM boot](restart.md#restart-only-ram-boot-2026-12-12),
Fastboot showed A active, both slots successful and bootable, retry counts
2 and 1, and no pending snapshot. Android returned on A with 100% charge.
No watchdog was reported, but the previous console was unavailable. No
flash, wipe, manual slot change or relock was requested.

## Execution marker, 2026-12-12

The [marker test](marker.md#pixel-6-test-2026-12-12) began on A with both
slots marked successful and bootable, unchanged retry counts and no pending
snapshot. The same Pixel returned directly to stock Android on A. ADB
confirmed startup, the expected firmware, unlocked orange state and 100%
charge. There was no second Fastboot session to recheck inactive-slot flags.
No flash, wipe, slot switch or relock was requested.

## Revised execution marker, 2026-12-12

The recovery kit passed verification. Android reported 100% charge and
Fastboot reported 99%. A was active, both slots were successful and
bootable, retry counts were 2 and 1 and no snapshot was pending.
The [single RAM boot](marker.md#revised-marker-test-2026-12-12) reached
PID 1 and the Pixel reset handler. The phone returned directly to Android
without an observed Fastboot stop. ADB confirmed a new boot ID, startup
complete on A, unchanged firmware and kernel, orange unlocked state,
external power and 100% charge at 26.7 °C. The raw boot reason was
`reboot` and the system reason was `bootloader`. No watchdog was reported.
The previous console is saved privately with the recovery kit. There was
no second Fastboot session to recheck B. No flash, wipe, slot change
or relock was requested.

## Timed ordinary restart, 2026-12-12

The recovery kit and platform tools passed verification. The Pixel reported
100% in Android and 99% in bootloader Fastboot. Slot A was active, both
slots were successful and bootable, retry counts were 2 and 1 and no
snapshot was pending. The [ordinary restart](restart.md#timed-ordinary-restart-2026-12-12)
succeeded after one temporary RAM boot. The console is saved privately.
ADB confirmed the same device, a new boot ID, startup complete on A,
unchanged firmware, kernel, bootloader and radio, unlocked orange state,
external power and 100% charge at 27.3 °C. There was no second Fastboot
session to recheck B. No flash, wipe, manual slot change or relock occurred.

## Timed USB test, 2026-12-12

The kit and tools passed verification. The Pixel reported 100% in Android,
99% in Fastboot, A active, both slots successful and bootable, retry counts
2 and 1 and no pending snapshot. The [USB test](usb.md#timed-usb-ram-boot-2026-12-12)
returned to Android after a controller timeout. ADB confirmed the same
device and USB port, a new boot ID, completed startup on A, matching
firmware, kernel, radio and bootloader, unlocked orange state, external
power and 100% charge at 28.1 °C. The console was saved privately.
No second Fastboot session was observed. B was not rechecked. No flash,
wipe, manual slot change or relock occurred.

## Native display test, 2026-12-12

The recovery kit and tools passed verification. Before the [display test](display.md)
Android reported 100% and 27.8 °C. Fastboot reported 99%, A active, both
slots successful and bootable, retry counts 2 and 1 and no pending snapshot.
The phone displayed the test pattern and restarted automatically. The same
device returned on the same USB port after a 53.215-second absence.

After startup completed, ADB confirmed a new boot ID, stock Android on A,
matching kernel, firmware, bootloader, radio and panel, unlocked orange
state and charging at 99% and 28.2 °C. The previous kernel console was
saved privately. No watchdog reset or second Fastboot session was observed.
B was not rechecked. No flash, wipe, slot change or relock was requested.

## Touchscreen test, 2026-12-12

The recovery kit and tools passed verification before one temporary
[touch test](touch.md). Android reported 100% and 28.4 °C. Fastboot
reported 100%, A active, both slots successful and bootable, retry
counts 2 and 1 and no pending snapshot. The touch driver explicitly
skipped its firmware update. The phone restarted automatically.

The same device returned on the same USB port after a 58.566-second
absence. ADB confirmed a new boot ID, completed Android startup on A,
matching firmware, kernel, bootloader, radio, display and FTM5 input
device, unlocked orange state, external power and 100% at 28.9 °C.
The previous console was saved privately. No watchdog or second
Fastboot session was observed. B was not rechecked. No flash, wipe,
slot change or relock was requested.

## NixOS interface test, 2026-12-12

The recovery kit and tools passed verification. Before the [interface
test](interface.md), stock Android reported 100% at 28.5 °C and Fastboot
reported 99%. A was active. Both slots were successful and bootable with
retry counts 2 and 1. No snapshot was pending.

Fastboot accepted one temporary boot at 22:41:28 UTC. Both subsequent
reset records showed normal boot. The Pixel returned on the same port
after a 57.922-second USB absence. ADB confirmed a new boot ID, stock
startup complete on A, matching firmware, kernel, radio, bootloader,
display and touch input, unlocked orange state and 100% at 29.1 °C on
external power. The console was saved privately. No fallback timer,
watchdog or second Fastboot entry was observed. B was not rechecked.
No flash, wipe, manual slot change or relock was requested.

## Battery monitor test, 2026-12-12

The verified kit and tools passed checks. Android reported 100% at
29.0 °C and Fastboot reported 99%. Slot A was active, both slots
successful and bootable, retry counts 2 and 1, with no pending snapshot.
The [battery monitor](power.md) recorded 24 samples. The USB controller
logged clock and runtime PM warnings. After the ordinary restart both
reset records showed normal mode and the same phone returned on the
same port after 58.654 seconds. ADB verified a new boot ID, completed
startup on stock A, matching firmware, radio, kernel and bootloader,
unlocked orange state, wired input online, 100% at 28.9 °C. B was not
rechecked. No flash, wipe, manual slot change or relock was requested.

## Wi-Fi discovery, 2026-12-12

The recovery kit passed checksum verification. Stock Android reported
100% at 29.3 °C. Bootloader Fastboot reported 100%, 4336 mV, active A,
two successful and bootable slots, retry counts 2 and 1, no pending
snapshot. Fastboot accepted one [Wi-Fi discovery](wifi.md) RAM boot
at 23:09:26 UTC. The owner confirmed nearby networks and signal levels.
The driver logged P2P cleanup errors at shutdown. The reboot notifier
reported a GBMS storage read failure. Both reset records showed normal
boot and the fallback timer did not fire.

USB returned after 58.805 seconds on the same port. ADB confirmed the
same Pixel, new boot ID, completed stock Android boot on A, expected
build, bootloader, baseband, kernel, display and touchscreen, unlocked
orange state and 100% at 29.2 °C on external power. B was not rechecked.
No flash, wipe, slot change or relock command was issued.

## UK Wi-Fi country verification, 2026-12-12

The stock kit passed verification. Android reported GB, 100% at 29.4 °C.
Fastboot reported 100%, both slots bootable and successful, retry counts
2 and 1, A active and no pending snapshot. One temporary boot at 23:15:47
UTC verified [GB before both scans](wifi.md#uk-test-on-2026-12-12).
The reboot notifier logged the existing GBMS storage read failure. Both
reset records showed normal boot. No fallback timer or kernel warning was
observed. USB returned on the same port after 59.288 seconds.

ADB confirmed a new boot ID and completed stock Android startup on A,
matching build, kernel, bootloader, radio, display and touchscreen,
unlocked orange state and 100% at 29.8 °C. B was not rechecked. No flash,
wipe, manual slot switch, relock or Android country override was requested.
Android initially reported country 00. By 23:17:34 UTC it reported GB
again without intervention.

## Wi-Fi connection, 2026-12-12

The stock kit passed checksum verification. Android reported GB, 100%
and 29.4 °C. Bootloader Fastboot reported 100%, slot A active, both
slots successful and bootable with retry counts 2 and 1, and no pending
snapshot. One temporary RAM boot at 23:23:12 UTC established a
[WPA2 connection with IPv4](wifi-join.md). The reboot notifier again
logged a GBMS storage read failure. The independent timer did not fire.
Both reset records showed normal boot.

The same device returned over USB on the same port after 63.113 seconds.
ADB confirmed a new boot ID, completed Android startup on A, matching
firmware, radio, kernel, bootloader, display and touch, unlocked orange
state and 100% at 29.9 °C. B was not rechecked. No flash, wipe, manual
slot switch or relock was requested.

## Live RAM session, 2026-12-12

Before the first untimed RAM trial Android reported 100% at 29.7 °C.
The stock kit verified successfully. Bootloader Fastboot reported 100%,
active A, two successful and bootable slots, retry counts 2 and 1 and
no pending snapshot. The host booted the first live image at 23:30:15 UTC.
The owner observed a working interface followed by a restart. The
saved console recorded an APC watchdog reset, 0x1 cluster 0, 0xcbca.
The Pixel returned on the original USB port after a 92.760-second
absence. ADB confirmed a changed boot ID, completed stock Android startup
on A, matching firmware and kernel, unlocked orange state, 100% at 30.4 °C.
The host requested no flash, wipe, slot change or relock.

The second live trial used the stock GS101 watchdog driver. The kit
passed verification again. Stock Android was on A at 100% and 30.5 °C.
Fastboot reported 100% and the same successful and bootable slot flags.
The host requested a temporary boot at 23:35:01 UTC. Fastboot accepted
the transfer and boot. No partition, slot or bootloader changes were
requested.

On the revised boot the owner confirmed that NixOS responded to touch
and System reported more than 90 seconds of uptime. USB observation
ended at 136 seconds without a return to Android. The owner reported
a blue idle screen that responded to a tap. This version kept the display
controller active during idle.

The owner subsequently used the restart menu. The previous console
confirmed the 30-second hardware watchdog at 22.07 seconds, the Android
restart selection at 348.45 seconds and an ordinary software reset to
normal boot. The GBMS storage read warning recurred. ADB confirmed a new
boot ID on the same USB port, stock Android on A, unlocked orange state,
100% charge and 31.0 °C. Charging, sustained operation and physical
power off remain unverified.

## Display sleep trial, 2026-12-12

Stock Android reported the GPIO input device at
`/sys/devices/platform/gpio_keys/input/input0/event0` with the name
`gpio_keys` and capability `KEY_POWER`. The phone reported GB, 100%
charge and 31.0 °C. Bootloader Fastboot reported 4333 mV, 100%, active
A, both slots successful and bootable, retries 2 and 1 and no pending
snapshot. The host issued one temporary boot of the
[display sleep image](live.md#display-sleep-image-on-2026-12-12)
at 23:42:29 UTC. Transfer and boot succeeded. No flash, wipe, slot
change or relock was requested.

The owner confirmed that a short side power button press took the
display fully dark. A second press restored the interface and touch
worked. The owner separately confirmed that after a minute of inactivity
the screen went fully dark and the side button restored the same app with
touch working. The blue idle screen did not recur. USB observation ended
at 136 seconds with the phone still detached. The session was left running.
No panel power measurements were taken.

On the subsequent return to stock, the previous kernel log confirmed
six paired display sleep and wake transitions and a user-requested
restart at 331.70 seconds. ADB confirmed Android on A, a new boot ID,
the same USB port, 100% charge and 31.6 °C.

## Manual suspend trial, 2026-12-12

Stock Android showed `s2idle [deep]` and platform bindings for the
ACPM debug, Exynos power-management and S2MPG10 RTC drivers. Android
restricted reads of wakeup flags and suspend counters. These checks run
inside the RAM session. The matched tree identifies the power key as a
wakeup source and uses suspend mode index 8.

At 23:51:55 UTC the phone reported 100%, 31.6 °C and GB. Both recovery
packages passed verification. Fastboot showed 100%, 4336 mV at the last
check, A active, both slots successful and bootable, retries 2 and 1
and no snapshot. Fastboot accepted one temporary boot at 23:52:05 UTC.
No flashing, slot change, wipe or relock was requested.

The owner reported a brief dark screen. Both attempts stopped at the
exact `freeze mem` string comparison before loading the RTC driver or
writing to the suspend interface. Neither was an early wake. The menu
requested restart at 70.40 seconds. The Pixel returned on the same USB
port after 102.985 seconds and Android completed startup on A with a
new boot ID, 100% charge and 31.4 °C.

The [revised build](live.md#manual-suspend-image-on-2026-12-12)
passed QEMU guard checks and the timed variants rebuilt. Android
reported GB, 100% charge and 31.5 °C. Bootloader Fastboot reported
4334 mV, unchanged slot checks and no pending snapshot. The host
requested one temporary boot at 23:55:46 UTC. Fastboot accepted it.

The second image programmed the S2MPG10 RTC alarm for 23:56:32,
ten seconds after the clock read. The kernel logged deep suspend entry,
secondary CPU shutdown and the Exynos pre-suspend counters. The pin
controller reported missing retention data. Firmware reported a power
down error and an APM watchdog reset. No completed resume was recorded.
The specific cause is unknown. The owner saw Fastboot. The next reset
record specified normal boot and the same phone returned over USB after
58.826 seconds. ADB twice confirmed stock Android running on A, a new
boot ID on the first check, 100% and 31.9 °C. The boot reason was
`watchdog,apm`. Both deep suspend builds have been retired.

## Suspend to idle trial, 2026-12-13

The [suspend-to-idle image](live.md#suspend-to-idle-image-on-2026-12-13)
uses the same kernel and an eight-second alarm. The preflight found the
matching phone, stock Android, GB, 100% charge and 32.2 °C. Fastboot
reported 4333 mV, both slots successful and bootable, A active, retries
2 and 1 and no pending snapshot. One temporary RAM boot was accepted
at 00:00:00 UTC. No flashing, slot change, wipe or relock was requested.

The owner confirmed that the phone woke on its own and showed a resume
time of about 7–8 seconds with working touch. The result requires a
successful kernel suspend write and an increment of the kernel suspend
success counter.
In the same session the owner repeated the test and pressed the side
power button after about three seconds. The interface reported an early
resume at about three seconds and touch worked again. These are short
supervised tests on wired input. Battery savings are unknown.

The subsequent Android return confirmed the wake sources. The kernel
reported IRQ 101 (`rtc-alarm0`) after 7.822 seconds and IRQ 84
(`gpio-keys: KEY_POWER`) after 1.764 seconds. These measured times
supersede the rough estimates above. The owner selected restart at
167.57 seconds. Stock Android was confirmed on A with a new boot ID,
100% battery and 32.0 °C.

## Core rehearsals, 2026-12-13

The first [core rehearsal](deep-suspend.md) used the temporary image
`cf8ed5022e28c14e4fbbbc95bdbbad3eeed78a17a1b248802adee94d7b37a9ad`.
Android reported 100% and 31.9 °C. Both stock archives verified and the
device and slot checks matched. Fastboot reported 4334 mV, 100%, A active,
both slots successful and bootable, retries 2 and 1 and no snapshot.
The boot started at 00:08:11 UTC. The kernel recorded the five-second
test delay, restored the original test setting and requested an ordinary
restart. ADB returned on the same port after 60.399 seconds and confirmed
a new boot ID, stock Android on A, 100% and 31.4 °C.

The second rehearsal used temporary image
`8fe0af4bb87ee4f2ac36740db087b872daf6f375eda45fa82380c3980617b188`
and the seven temporary bindings. Android reported GB, 100% and
31.8 °C. The same bootloader checks passed with 4334 mV. Fastboot
accepted the RAM boot at 00:12:05 UTC. All 18 non-USB domains reached
sync and reported turn_off = 1. Client mask 7f and domain sync mask
7fff7 held through the core test. The pre and post SoC and MIF counters
stayed at zero as expected for a rehearsal. ADB returned after 60.421
seconds. The same device completed stock Android startup on A with a
new boot ID, 100% and 31.6 °C. Neither test changed slots or requested
flashing, erasure or relocking.

## Deep sleep with synchronized domains, 2026-12-13

The one-shot firmware image SHA-256 was
`874bd920e704eb33dfd52f13f41235ac3e81e93346f6f4a97f5311ebdd5647a0`.
The preflight confirmed GB, 100% and 32.0 °C. Fastboot reported
4336 mV and unchanged slot and snapshot checks. A temporary boot
began at 00:15:43 UTC. All 18 non-USB domains synchronized and both
client masks matched. The kernel entered deep suspend at 00:16:18 UTC
and reported IRQ 101 (rtc-alarm0) on resume. The suspend call lasted
7172 ms. The success count, SoC sleep count and memory interface
sleep count each advanced from zero to one. The early wake count
remained zero. The domain masks held after resume. The service
requested an ordinary restart. The same phone returned after 62.231
seconds and ADB verified a new boot ID and Android on A at 100% and
31.9 °C. The one-shot test did not attempt display restoration.
No flashing, wipe, slot change or relock was requested.

## Interactive deep sleep trial, 2026-12-13

The [interactive image](live.md#interactive-deep-sleep-image-on-2026-12-13)
passed the image and device checks. Android reported GB, 100% and 32.0 °C.
Fastboot confirmed the same firmware, active slot A, no snapshot update
and 4333 mV at the last check. At 00:20:40 UTC Fastboot accepted one RAM
boot. The live session has no USB console. No flashing, slot changes,
erasure or bootloader state changes were requested.

The Mac saw no USB return during the 136-second observation window.
The owner selected **Power → Deep sleep → Confirm deep sleep** and
confirmed that the display returned automatically after about 7–8 seconds,
showed **Deep sleep verified** with an elapsed time and responded to touch.
This timing is the owner's estimate. The 7172 ms kernel measurement
above belongs to the separate one-shot trial. The live session was left
running in RAM.

## Storage and startup checks, 2026-12-13

Android reported GB7N6 MP1.0, build CP1A.260305.018, unlocked orange
on slot A. The owner had restarted from the interactive session. Android
reported file encryption and normal boot. A separately authorized
Fastboot inspection at 00:31 UTC found the same bootloader and radio,
both slots successful and bootable, retry counts A 2 and B 1, no
snapshot update, 100% and 4334 mV. Android completed startup on A
with a new boot ID. No manual slot changes were made.

| Object | Observed location | Bytes |
| --- | --- | ---: |
| boot_a | sda13 | 67,108,864 |
| boot_b | sda21 | 67,108,864 |
| userdata | sda27, physical, shared | 118,398,996,480 |
| metadata | sda8 | 16,777,216 |
| fips | sda9, physical, shared | 2,097,152 |

The first UFS diagnostic at 00:34 UTC omitted the stock FIPS options.
The link initialized, but the crypto driver rejected a zero range and
panicked at 0.546 seconds before the self-test write. Stock Android
recovered on A. **Retire this image** (SHA-256
`34fd340a93dba0f7244188ee076edf36693305b70a571f33a02a19bf15ef85ba`).
Never bypass the crypto check.

After separate approval for the stock test write, Fastboot confirmed
the 2 MiB FIPS partition and 4 KiB logical blocks. The corrected RAM
probe at 00:37:54 UTC matched the stock boot parameters and checked
their readback before loading the host driver. Encryption and decryption
verification passed. The stock driver used the first 4 KiB test block in
`fips`. The diagnostic checked controller binding, physical paths,
partition names, sizes and logical block size via sysfs at 0.567 seconds.
Its userspace created no block nodes and mounted no phone storage.
The kernel restarted at 20.809 seconds. USB returned after 52.787
seconds. ADB confirmed stock Android startup on A at 100% and 31.3 °C.
Image SHA-256 was
`5144d61d6882f39222299b269847dcd6bbfb8a8f394e76b84f69520564cb8fef`.

The independent entry check at 00:43:18 UTC omitted storage drivers.
The actual bootconfig matched the normal marker, slot, verified boot
state, bootloader and private identity (seen and matched masks 0x3d).
That boot would select NixOS. USB returned after 53.405 seconds and
Android completed boot on A at 100% and 31.0 °C. No phone test here
flashed an OS, wiped data, changed the active slot or relocked the phone.

## Offline installation pair, 2026-12-13

The [private build](install.md) uses the stock kernel, boot header v4,
a separate entry executable and a UUID-paired ext4 volume with 28,906,005
blocks. The unsigned AVB hash footer and unpacked payloads verified.
The sparse transport is 220,407,492 bytes, below the 261,095,424-byte
Fastboot limit. The offline planner rechecked the saved Fastboot
snapshot, both stock ZIPs, platform tools, original boot image and the
private pair.

In ARM64 QEMU, the boot payload started NixOS systemd. Its service
checked the matching volume, saved the Sketch drawing and selected ink,
then restored them on the next boot. Both unmounts and offline
filesystem checks passed. A changed UUID was rejected before mount.
Separate tests covered an incomplete temporary save and an invalid
committed file. The recovery branch reached the original vendor
first-stage init. That init failed loading cmupmucal on the virtual
board and restarted. The recovery menu was not reached. The
combined candidate has not been booted or installed on the phone.

## Targeted stock recovery rehearsal, 2026-12-13

The owner authorized restoring the matching Google boot image on A
and a stock recovery factory reset. They confirmed account access,
no personal data to save and no update pending. No personal backup
was made. Android reported zero accounts. The Mac was on AC power.
Both Google archive checksums and the platform tools matched the
[recovery kit](stock-recovery.md). The factory archive yielded the same
64 MiB stock boot image as the earlier extraction. The SHA-256 was
`05c2fd51bc1472a77ac524b579c7e677e604d4cf1557f9dd8dec69034c9aa0ab`.
The SHA256_RSA4096 footer, partition hash, fingerprint, rollback
index, boot header and empty generic ramdisk all checked out.

The owner entered hardware Fastboot from power off. The Mac verified
the same phone and port, bootloader Fastboot with Volume Down entry,
100% battery, 4336 mV, no snapshot update and the original partition
geometry. At 00:51:34 UTC platform tools 37.0.4 sent 65,536 KiB and
reported a successful write of stock `boot_a` in 1.629 seconds total.
Fastboot read super metadata. The only Fastboot write was to `boot_a`.
No slot selection, relock, bootloader or radio update was requested.

| Checkpoint | Active | A successful | A retries | B successful | B retries |
| --- | --- | --- | ---: | --- | ---: |
| Before | A | yes | 2 | yes | 1 |
| Immediately after write | A | no | 3 | yes | 1 |
| After Android boot, before reset | A | yes | 2 | yes | 1 |

Both slots remained bootable. The first post-write check stopped on the
changed A flag. After confirming the [expected transition](https://source.android.com/docs/core/architecture/bootloader/updating),
we booted Android once. At 00:52:18 UTC ADB confirmed startup. Build,
kernel, bootloader, radio, slot, unlocked orange state, panel and touch
device matched. Android reported charging at 100%, 30.3 °C, Wi-Fi
enabled and no SIM. Fastboot confirmed the restored success flag.
At 00:53:28 UTC the Mac identified the same phone in ADB recovery mode.

The owner confirmed **Data wipe complete**, Android Welcome, working
touch and Wi-Fi discovery. The same phone appeared on USB after reset.
The owner again entered Fastboot from power off with the hardware buttons.
At 00:55:50 UTC the serial and USB port matched, A was current, both
slots were marked successful and bootable with retries A 2 and B 1, and
there was no pending snapshot. The bootloader and radio matched the
preflight. Charge was 100% at 4332 mV. The bootloader remained unlocked.
The Mac requested a normal boot and detected the same Android USB
device on the original port at 00:56:09 UTC.

The [targeted stock restore](stock-recovery.md#targeted-stock-boot-restore-on-a)
and Android factory reset succeeded from the original stock installation.
No NixOS partition image was written. The test did not restore a
nonbooting installation or NixOS ext4 userdata, exercise Google's full
factory script, boot B, check Wi-Fi association or test cellular service
(no SIM). Android's success acknowledgment is a prerequisite to address
in the [installation design](install.md#required-before-installation).

## Slot metadata diagnostic 2026-12-13

After the targeted restore, Android debugging was reauthorized. The Mac
verified the same CP1A.260305.018 device, unlocked on A, GB region, 100%
charge and 33.6 °C. Android resolved the controller's `devinfo` link to
`sdd1`. Bootloader Fastboot reported 8,192 bytes for that partition, a
4,096-byte logical block, 4,334 mV, no pending snapshot and both slots
successful and bootable. Retry counts were A 2 and B 1.

After the QEMU restart check, one owner-approved RAM boot ran the
[metadata probe](slot-read.h). The temporary boot image SHA-256 was
`9b857c06d39d45cbe25e1f48f87a05695858924c624fced7427e7cb91a9d359b`.
The stock UFS self-test ran with the verified parameters and reported
encryption and decryption verification passed. This includes the usual
4 KiB test write to `fips`. The probe opened `devinfo` read-only and
requested the eight-byte header and the eight-byte A/B record. It found
version **3.15**, A retry 2 with flags `0x0e` and B retry 1 with flags
`0x0a`. These agree with Fastboot. Reserved bytes were not logged.
The source now also pins the observed partition size.

The kernel requested an ordinary restart at 20.81 seconds. USB returned
on the same port after 53.18 seconds. Android completed boot with a new
boot ID, the matching stock firmware, 100% charge and 33.1 °C. The
diagnostic did not write a slot record, mount userdata or flash anything.
This first probe observed only a successful record. The
[later pending probe](#pending-slot-validation-2026-12-13) used the
same layout and the installed build's decision logic.

## Offline slot acknowledgment checks 2026-12-13

Both installed variants passed two boots on disposable ext4 images with
the matched kernel and vendor ramdisk. The opt-in guest checked the full
boot image on both starts. The simulated partition changed only at byte
49, from `0x0c` to `0x0e`, and the next boot accepted it read-only.
The checks also restored the drawing, rejected an unrelated volume
before mounting and reached stock init on the recovery branch. All
filesystem checks passed. The opt-in pair passed the offline planner
against the saved 00:31 UTC snapshot and matching recovery archives.
This checks the saved test artifacts only. It does not establish current
device state or grant installation approval.

## Pending slot validation 2026-12-13

The owner authorized one same-build stock `boot_a` flash, one temporary
slot probe, Android startup and a Fastboot recheck. The owner confirmed
no needed data and no pending update. Android reported zero accounts.
No personal backup was made. The Mac was on AC power. The host verified
the two stock archive hashes, platform tools and the exact 64 MiB signed
stock boot image against a fresh extraction. The image hash, partition
hash, rollback index, build fingerprint and v4 header matched the
[previous rehearsal](#targeted-stock-recovery-rehearsal-2026-12-13).

Bootloader Fastboot matched the phone, port, firmware, unlocked state,
partition layout, no pending snapshot and 100% charge at 4334 mV. At
01:13:38 UTC the single stock write completed in 1.637 seconds.
The subsequent RAM probe SHA-256 was
`f2da135e7b8e114d2ba04e28d98742f9bf6451c13ac5a9e138fa3c39dfba2997`.

| Checkpoint | A successful | A retries | B successful | B retries |
| --- | --- | ---: | --- | ---: |
| Fastboot before stock write | yes | 2 | yes | 1 |
| Fastboot after stock write | no | 3 | yes | 1 |
| RAM probe reading devinfo | no | 3 | yes | 1 |
| Fastboot after Android startup | yes | 2 | yes | 1 |

A stayed active and both slots remained bootable. The stock UFS driver
passed its usual FIPS self-test, including the 4 KiB test write. The
probe opened `devinfo` read-only. It reported version 3.15, A flags
`0x0c`, B flags `0x0a` and all four reserved slot bytes zero. The
[shared planner](slot-plan.h) blocked acknowledgment with three tries
remaining. This RAM boot left all tries intact. The two-try **pending**
record remains a model of the first normal startup. Android had already
acknowledged success by the time Fastboot next read two tries.

The kernel requested restart at 20.80 seconds. USB returned on the
same port after 53.605 seconds. Android completed startup. After the
Fastboot recheck the Mac requested normal boot at 01:15:25 UTC.
At 01:15:47 UTC the original device had completed another Android boot
on A with a new boot ID, CP1A.260305.018, matching firmware and kernel,
100% charge and 30.2 °C. The bootloader remained unlocked. There was
no wipe, manual slot selection, direct slot write by the probe, NixOS
installation, firmware upgrade or relock.

Both installed builds passed a [regression test](check-slot.h) using the
observed three-try record on a disposable file. Both the plan and commit
requests rejected it and left the bytes intact. The test then modeled
consumption of one try in the file and verified eligibility. No NixOS
acknowledgment was attempted on the phone.

## Installed boot trial 2026-12-13

The owner authorized one supervised [boot-only trial](boot-trial.md)
and restoration of the matching stock `boot_a`. They confirmed no
needed data, account access and no pending update. Android reported
zero accounts. No personal backup was made. The Mac verified the kit
hashes, platform tools, stock signature, rollback index, boot header
and a fresh extraction matching the saved Google image. The Mac was
on AC power. USB identity, port, firmware, charge (100%, 4334 mV),
unlocked state, both slots, pending snapshot status and partition
geometry matched. Each write had a separate read-only plan and repeated
checks against the paired serial, exact hash, 64 MiB size and `boot_a`
target. QEMU started the service and exercised the stock init handoff.

| Artifact | SHA-256 |
| --- | --- |
| Trial boot image | `fd49c966e3b0bd3693e6041d07ec0dc41c32bcbce47ad8d642bc470d4895f5c2` |
| Trial generic ramdisk | `55faa57f1501f11ade6a9d102897eac03f6e4b0bf86ee04251ee9383dcc02a1f` |
| Restored Google boot image | `05c2fd51bc1472a77ac524b579c7e677e604d4cf1557f9dd8dec69034c9aa0ab` |

Fastboot completed the trial write at 01:21:22 UTC. The host issued a
single **normal reboot** at 01:21:26. The owner saw NixOS with
**Slot A pending / 2 tries**. The first attempt to return to Fastboot
showed the unlock warning and started NixOS again. The second hold
reached hardware Fastboot after a total USB absence of 137.531 seconds.
The entry reason was `vol down pressed`. The first startup's console
was superseded. The exact cause of the missed Fastboot entry is unknown.

| Observation | A successful | A tries | B tries |
| --- | --- | ---: | ---: |
| Before trial | yes | 2 | 1 |
| After trial flash | no | 3 | 1 |
| First NixOS home screen | no | 2 | 1 |
| Second NixOS console | no | 1 | 1 |
| Hardware Fastboot | no | 1 | 1 |
| After Google boot restore | no | 3 | 1 |
| After stock Android startup | yes | 2 | 1 |

The final NixOS console records `/oriole-entry` at 0.258 s and the
NixOS stage-1 service under systemd at 1.343 s. The stock UFS driver
passed both FIPS checks. Its 4 KiB test write can run on each startup.
The read-only probe found A flags `0x0c` with one try and B flags
`0x0a` with one try. The planner rejected that state. The display
committed, the FTM5 input device bound and the UI became active at
1.677 s. Touch interaction was not independently confirmed. At 22.014 s
the watchdog was active. At 33.167 s the GPIO hold was detected and at
33.297 s Linux logged a restart targeting the bootloader. No direct
slot acknowledgment was attempted by NixOS.

With one retry left, the Mac restored the signed Google image at
01:23:57 UTC before any further normal boot. Android reported successful
slot acknowledgment at 01:24:22. Fastboot independently confirmed both
slots successful and bootable, A active, original counters, unchanged
firmware and no pending snapshot. A second Android startup completed at
01:25:10 on CP1A.260305.018, unlocked orange, 100% battery at 31.5 °C.
Provisioning and Wi-Fi remained enabled. No wipe, userdata mount by
NixOS, firmware update, slot selection or relock was requested.

This demonstrates restoration from the installed trial with Android
userdata intact. It does not test the persistent pair, restoration from
ext4 userdata, the hardware recovery menu with the selector, reliable
software Fastboot entry, or a NixOS success write. Avoid repeating the
exit experiment on a pending slot. A second missed entry could exhaust
the remaining retry and expose the unverified fallback slot.

## One-time Fastboot request, 2026-12-13

The [revised RAM diagnostic](fastboot-return.md) reached Fastboot twice
without button input. The bootloader identified the one-time command
on both returns. A remained active with both slots successful. The
phone returned to stock Android CP1A.260305.018 at 01:33 UTC.

## Installed Fastboot return 2026-12-13

The owner authorized one boot-only trial, the stock FIPS self-test,
the restricted one-time command and restoration of Google's `boot_a`.
The owner confirmed backup or disposable data, account access and no
pending update or recovery work. No personal backup was made. The Mac
verified both firmware archives, platform tools, signed stock image,
kernel, private pairing and partition sizes. QEMU exercised the NixOS
and stock init paths. The touch tests checked the restricted menu,
cancellation and loss of wired power. No persistent state volume or
slot writer was included in the trial.

| Artifact | SHA-256 |
| --- | --- |
| Trial boot image | `84eadec38135b925a2e07e862c082122c8c6bc1d49a5fa741ed98ff1238442c4` |
| Trial generic ramdisk | `c86bbcdc94a937c5a5158635d8386b317c7fca2031c04ae26961f60e609d8310` |
| Restored Google boot image | `05c2fd51bc1472a77ac524b579c7e677e604d4cf1557f9dd8dec69034c9aa0ab` |

The Mac flashed only `boot_a` at 01:39:48 UTC and requested a normal
boot at 01:39:57. The NixOS stage-1 service started under systemd at
1.339 s. Google's UFS encryption and decryption checks passed. NixOS
read A pending with two tries at 1.482 s. Restart checks passed at
22.042 s. The touchscreen confirmation arrived at 25.333 s.
The [one-time command](fastboot-return.md) matched the consumed suffix
case, so NixOS restored one byte in `misc`, verified the full block at
25.340 s and restarted at 25.469 s.

The same USB device returned after 46.459 s. Fastboot reported
`enter-reason: bootonce-bootloader` and two tries. The owner saw
Fastboot before Android. The host restored the signed Google image at
01:40:51 and restarted Android. A separate Fastboot check confirmed
the original slot flags and counters, both slots bootable, A active
and no pending snapshot.

| Observation | A successful | A tries | B tries |
| --- | --- | ---: | ---: |
| Before trial | yes | 2 | 1 |
| After trial flash | no | 3 | 1 |
| Installed NixOS | no | 2 | 1 |
| One-time Fastboot entry | no | 2 | 1 |
| After stock restore | no | 3 | 1 |
| After Android startup | yes | 2 | 1 |

At 01:42:05 UTC the final Android startup was complete on the matching
stock build with the bootloader unlocked, provisioning intact, Wi-Fi
enabled and battery at 100% and 31.4 °C. NixOS did not mount userdata
or write `devinfo`. No wipe, firmware update, slot switch or relock was
performed. This validates one exit from the boot-only trial. Persistence,
recovery after replacing userdata and a NixOS success write remain
untested on the phone.

## Installed boot acknowledgment 2026-12-13

**Fastboot confirmed the NixOS acknowledgment before Android ran.**
The owner authorized one [boot-only trial](slot-success.md#boot-only-acknowledgment-trial)
and a single exception for the A success bit in `devinfo`. Authorization
also covered the UFS self-test, the one-time Fastboot request and
restoring the matching signed Google boot image. The owner confirmed
backup or disposable data, account access and no pending update or
recovery work. No separate personal backup was made.

The Mac verified the factory and OTA archives, tools, boot images,
kernel, firmware, private pairing, hardware identity and storage layout.
The trial excluded the userdata mount. QEMU exercised the systemd
service, synthetic pending state, private nonce file and stock init
handoff. Disposable files covered mismatched images, stale slot state,
write failure and readback. The phone and Mac were on wired power.

| Artifact | SHA-256 |
| --- | --- |
| Trial boot image | `186af24015205bc38390a6b241e67ce9aaceb49298013e12493389bb13db14a5` |
| Trial generic ramdisk | `6b8d056ea0a5b91a17ef0141be699f57a0da282b62072bb6bba118c1109b7681` |
| Restored Google boot image | `05c2fd51bc1472a77ac524b579c7e677e604d4cf1557f9dd8dec69034c9aa0ab` |

The host flashed only `boot_a` at 01:46:30 UTC and requested a normal
boot. NixOS started under systemd at 1.343 s and Google's stock UFS
self-test passed. At 1.502 s NixOS read A pending with two tries and
flags `0x0c`, B successful with one try and flags `0x0a`. Restart
checks passed at 22.060 s. The read-only plan and full boot image
check finished at 61.408 s.

The owner tapped **Mark slot A successful**. After fresh checks, the
writer requested one byte at offset 49, changing `0x0c` to `0x0e`.
It synced and verified the expected record including a read-only
reopen at 67.626 s. The check covered the version and slot fields.
Other factory fields were neither exported nor independently compared.
The owner saw success and confirmed the Fastboot action. At 78.837 s
the service checked the updated record, restored the leading byte of
the consumed `misc` command, verified the block and restarted.

The same device returned after 99.917 s of USB absence. At 01:48:13
Fastboot reported `enter-reason: bootonce-bootloader`. A was active,
bootable and successful. The host restored Google’s image at 01:48:19.
That flash cleared the flag again. Android then booted, and a separate
Fastboot inspection confirmed both slots successful and bootable.

| Observation | A successful | A tries | B tries |
| --- | --- | ---: | ---: |
| Before trial | yes | 2 | 1 |
| After trial flash | no | 3 | 1 |
| NixOS startup | no | 2 | 1 |
| Fastboot after NixOS acknowledgment | yes | 2 | 1 |
| After Google boot restore | no | 3 | 1 |
| Fastboot after Android startup | yes | 2 | 1 |

The final stock boot completed by 01:49:20 UTC with CP1A.260305.018
on A, the bootloader unlocked, provisioning intact, Wi-Fi enabled
and battery at 100% and 31.4 °C. NixOS never mounted userdata.
No wipe, firmware change, slot switch or relock was requested.
This established that the acknowledgment survived a restart into
Fastboot. The next trial checked a second normal NixOS boot.

## Consecutive installed boots 2026-12-13

**The second normal NixOS boot started with A already successful
and two tries left.** The owner authorized two boots of the same
[acknowledgment trial](#installed-boot-acknowledgment-2026-12-13)
with one success-bit write on the first boot, the stock FIPS self-test
and a one-time Fastboot return on each boot, then stock restoration.
The owner confirmed backup or disposable data, account access and no
pending update or recovery work. No personal backup was made.

The Mac rechecked both recovery archives, platform tools, firmware,
hardware identity, USB port, power, partition layout and slot state.
The trial image, generic ramdisk and signed stock image matched all
three hashes in the preceding record. Both boot images passed AVB
verification, including the stock signature. The trial is unsigned.

The host flashed the trial to `boot_a` once at 01:50:45 UTC. The owner
saw **Slot A marked successful** after the first acknowledgment and
returned to Fastboot. USB was absent for 88.845 seconds. The host
saved the successful flag and retry counts before requesting another
normal boot at 01:52:23. There was no intervening flash, RAM upload,
slot selection or Android startup.

The second session replaced the first kernel console. The saved
second console shows the NixOS service under systemd at 1.346 s and
the stock UFS checks passing. At 1.491 s it recorded A with flags
`0x0e` and two tries, B with `0x0a` and one try. The owner saw
**Slot A already marked successful** in System. There was no second
acknowledgment event. The service rechecked the slot on the Fastboot
action at 23.405 s, verified the one-byte `misc` request and restarted
at 23.552 s. USB was absent for 42.312 seconds. Both returns reported
`enter-reason: bootonce-bootloader`.

| Observation | A successful | A tries | B tries |
| --- | --- | ---: | ---: |
| Before trial | yes | 2 | 1 |
| After trial flash | no | 3 | 1 |
| Fastboot after first NixOS boot | yes | 2 | 1 |
| Second NixOS startup | yes | 2 | 1 |
| Fastboot after second NixOS boot | yes | 2 | 1 |
| After Google boot restore | no | 3 | 1 |
| Fastboot after Android startup | yes | 2 | 1 |

At 01:53:14 UTC the Mac restored Google's signed `boot_a`. Android
booted and a separate Fastboot inspection confirmed both slots
successful and bootable, A active and no pending snapshot. The final
stock Android startup was complete by 01:54:14 UTC on CP1A.260305.018
with provisioning intact, Wi-Fi enabled, the bootloader unlocked and
battery at 100% and 32.5 °C.

The success bit survived a second normal boot without another
acknowledgment or a lost retry. The test used a warm restart through
Fastboot. NixOS never mounted Android userdata. No wipe, slot switch,
firmware change or relock was requested. A cold power cycle and the
persistent NixOS installation remain untested on this phone.

## Persistent Sketch storage and stock reset, 2026-12-13

The [storage rehearsal](persistence.md) replaced only physical
`userdata` with unencrypted ext4 while retaining the signed Google boot
image. The first RAM session blocked the mount. After correcting the
extended block device number check, two identical RAM boots saved and
restored the same drawing and ink setting. Fastboot recorded all three
one-time returns without a slot flag or retry count change.

Stock Recovery completed a factory reset from the ext4 layout. The
owner confirmed Android Welcome, touch and Wi-Fi discovery. The Mac
verified hardware Fastboot entry again and requested a normal reboot.
The combined boot and userdata installation remains untested.
The same Pixel returned over USB and the owner confirmed that Android
reached setup again after the final reboot.

## Combined installation, 2026-12-13

The [combined build](combined.md) booted twice from internal storage on
the inspected Pixel. Fastboot verified A successful with two tries
after the first boot. The owner confirmed the drawing and ink survived
the second boot and the success flag remained set. NixOS was left
installed on A. Restoring both targets together remains untested.

## Wired input after installation, 2026-12-13

The owner [checked the existing Battery page](power.md#installed-wired-input-test-2026-12-13)
in the same installed system. Unplugging produced a discharge reading.
A brief positive reading after reconnecting settled to −2 mA with a
0 mA average at 96%. The lower-charge check was paused. The revised
monitor has only run in host tests and QEMU.
