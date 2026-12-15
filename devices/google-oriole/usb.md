# Pixel 6 USB diagnostic

The 2026-12-12 tests used the unlocked, inspected Oriole on stock
`CP1A.260305.018`. These RAM test images are unsuitable for
installation. Follow the [recovery requirements](../../docs/recovery.md).

## Design

The [diagnostic](usb.c) uses the installed build's Linux kernel with a
Nix-built static init. It mounts sysfs and configfs, checks the running kernel
release and device tree, and reads an allowlist of drivers from the stock
vendor ramdisk. The original 43-module version omitted the Pixel restart
driver. The revised version checks [restart prerequisites](restart.md)
before USB setup. The host must check the exact phone separately.
The driver list excludes UFS. No storage filesystem, shell or Android service
is started by this program. The test does not establish that kernel drivers
or firmware never write to the device.

The [Linux gadget interface](https://docs.kernel.org/usb/gadget_configfs.html)
exposes one ACM function. The program expects the USB controller to be
`11110000.dwc3`. It tries to advertise `Oriole PID1 USB v1` with a fixed
test identifier, then send `ORIOLE-PID1-USB-V1` twice per second. After
the [restart driver checks](restart.md#timed-ordinary-restart-2026-12-12)
the current build loads USB modules early. The controller and PHY both
reference the Type-C controller through `extcon` in the merged device
tree. The module list places regulators and Type-C ahead of the PHY
and DWC3. Gadget configuration requires both the minimum delay and
confirmation of the Google BMS placeholder.

The controller wait is capped at 10 seconds and serial output at 40
attempts. PID 1 stops starting USB module loads at 8 seconds and stops
polling, binding or attempting writes at 38 seconds of monotonic uptime. A
kernel call can still block. A completed local write alone cannot prove
the host received a heartbeat.
A separate process requests a restart after 45 seconds if init stalls. This
depends on reaching userspace and a working kernel restart path. Charging
in the diagnostic remains unverified.

## Host checks

1. Build with `nix build .#oriole-usb -o result-usb` on ARM64 Linux.
   Use the [handoff packaging and QEMU instructions](handoff.md) with
   `result-usb/initrd.lz4` in place of the handoff initramfs. Keep the
   verified stock inputs and all packed images private.
2. Check each driver against the matching vendor ramdisk and its
   `modules.dep`. The current list contains 45 files in dependency order. QEMU
   reached PID 1, checked the files and configured an unbound ACM function
   before restarting. QEMU skips driver insertion and USB controller binding.
3. The Mac [observer](watch-usb.py) runs for 75 seconds with
   `python3 devices/google-oriole/watch-usb.py`. It issues no boot commands.
   It checks the product, vendor and product IDs and fixed serial string
   before reading the associated callout port. Pass the original USB
   location ID to `watch(location=...)` to restrict observation to that
   physical port. Run `python3 devices/google-oriole/test_usb.py` to
   exercise descriptor filtering and a split heartbeat over a pseudo-terminal,
   including a disconnect between the two halves.

## Initial physical observations

Both tests used platform tools 37.0.4 and a 70-second observation window.
Fastboot accepted both uploads and boot requests. The phone reported 99%
charge before each attempt. No flash, wipe, slot change or relock was requested.

| RAM package | Bytes | Result |
| --- | ---: | --- |
| Boot header v4 | 16,646,144 | USB detached for 1.84 s, then Fastboot returned with `reboot bootloader`. Both slots remained successful and bootable. |
| Same payload with a hash footer | 67,108,864 | Fastboot disconnected. No matching descriptor or heartbeat during the observation window. |

The second package contained the entire first package followed by an
unsigned AVB SHA-256 hash descriptor and padding. The rollback index matched
the stock boot image, flags were zero and no key was installed. The host
verified the hash with avbtool and compared both unpacked payloads. The
different USB timing cannot identify which boot stage was reached.

The Mac recorded the same Pixel back on its pre-test Google USB interface
about 93 seconds after the second disconnect. Android shell requests returned
`error: closed` both before and after the experiment. The owner confirmed
that Android was back on screen and later enabled USB debugging.

| Artifact | SHA-256 |
| --- | --- |
| Generic initramfs | `ef1db8fab49f3560ea8713a240a1570aa39818d12670b64cffe4eb664a7ca372` |
| First package | `626c88ae6e72dbbcfe81c0012a0ade9b055b7b0781cb33f0ec2eaba8c41b39a8` |
| Second package | `8f4da0ac6255e4fe1651e0ffddd2ee600f11d2a319acb425c5d045485df763df` |

## Previous boot console

The previous console identified a 31,172,104-byte vendor ramdisk followed by
the 59,069-byte test ramdisk. The command line included `rdinit=/init`. The
kernel logged `Run /init as init process` at 0.318 s, requested a restart at
3.321 s and reported `Reboot failed -- System halted`. The following boot
reported an early APC watchdog reset. The three-second gap matches the error
path in the tested program. Its own messages were absent because it relied
on the normal console, which was disabled. There is no evidence of the USB
driver chain or heartbeat completing.

The bootloader selected SoC DTB index 1 and overlay ID `0x20304`, revision
`0x10000`. Applying that overlay from the matching factory image reproduced
the logged `Oriole DVT` model. Its root compatible list is
`google,GS101 Oriole` and `google,GS101`. The tested binary searched for
lowercase `google,gs101`, which fails on this tree before driver loading.
The log does not name the failed check directly.

## Board correction

The revised diagnostic checks whole NUL-separated strings, requires the
Oriole-specific compatible, and reports progress and errors to the kernel
log as well as stderr. Run `sh devices/google-oriole/check-usb-board.sh`
on Linux with a C compiler. Pass the merged DTB path as an optional argument
to check the actual properties with Python 3 and `fdtget`.

The board test passed with the merged DTB and rejected generic GS101,
another board, incomplete strings, host mode and missing mode. ARM64 QEMU
logged ACM setup with the vendor ramdisk.

## Timed USB RAM boot, 2026-12-12

**No USB descriptor or heartbeat reached the Mac. The ordinary restart
worked.** One temporary boot at 22:12:15 UTC used the stock kernel,
the 45-module allowlist and a verified unsigned hash footer with the
stock rollback index and zero flags. The Mac monitored the original port
for 75 seconds. The same Pixel returned on Android USB after 65.875 seconds.
See the [device checks](inspection.md#timed-usb-test-2026-12-12).

| Tested artifact | SHA-256 |
| --- | --- |
| 60,993-byte ramdisk | `884827ce5f4afebbaf4868f637f5241ff6c0e6e76fa93fb7ad1250c607d33f72` |
| 64 MiB RAM image | `3f1c503792b4fbc85405b19ffb88a991436af82bc07addb0bcff1c891debfca5` |

The previous console shows where this version stopped.

| Kernel uptime | Event |
| ---: | --- |
| 0.339 s | PID 1 started and the board check passed. |
| 0.409 s | Pixel restart driver bound. |
| 20.810 s | PID 1 confirmed the Google BMS placeholder. |
| 20.811 s | The unbound ACM function was configured. |
| 20.892–20.912 s | The HSI0 subdomain, PHY and Exynos DWC3 probes timed out with −110. The parent HSI0 power domain came online just afterward. |
| 20.914 s | All module insertions had returned successfully. |
| 31.011 s | All five expected USB binding links and the device controller were absent. No serial write was attempted. |
| 34.011–34.024 s | PID 1 requested an ordinary restart and the Pixel handler ran. Both subsequent reset records showed normal mode. |

## Follow-up on the host

Waiting until 20.8 seconds to start driver loading missed the kernel's
deferred probe window. The stock `modules.dep` requires DWC3 before
`exynos-pd`, while the device tree places the PHY, USB controller and
HSI0 subdomain under the power domain supplied by `exynos-pd`. The
current code starts module insertion early, after checking the restart
driver bindings. The Google BMS wait still precedes gadget setup and
ordinary restart, including when a USB module fails to load.

There is a separate Type-C dependency. The merged tree routes
`in-switch-gpio` on `max77759tcpc@25` through `max20339ovp@35`.
Stock Android confirmed that supplier link from `12-0025` to `12-0035`.
The [reference Type-C driver](https://android.googlesource.com/kernel/gs/+/6269afd8d08df762856d47c57bd73dcb2d1d550b/drivers/usb/typec/tcpm/google/tcpci_max77759.c#2413)
can defer until the GPIO exists. The timed image omitted `max20339.ko`.
The [reference MAX20339 driver](https://android.googlesource.com/kernel/google-modules/bms/+/183509aff980610401869deca9f6ce8836980fe7/max20339.c#128)
programs power settings and cycles the input switch during probe.
Its interrupt GPIO also references the PMIC at `12-0066`. The console
does not establish the precise cause of the missing Type-C binding.
Do not bypass input protection or assume that the timing change alone
can establish a working serial connection.

The early-load ramdisk passed simulated deadline checks, the merged
board checks, and QEMU with and without vendor files. Its SHA-256 is
`d4537953ffe5fa522297361fe1098c9240a5359a68ad4b36fe71cf1b521ca084`.
It has only run on the host. It still omits MAX20339. QEMU cannot
evaluate the phone's electrical behavior or prove physical driver binding.
