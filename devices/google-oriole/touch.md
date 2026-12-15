# Pixel 6 touch diagnostic

This extends the [display test](display.md) with direct Linux input and
two alternating display buffers. It runs without Android userspace. The
owner can tap three outlined squares and drag fingers across the screen.
The squares fill in and each contact leaves a trail. No controls install
anything or request a reboot. The diagnostic logs aggregate counts only.

## Scope and firmware

The inspected CP1A.260305.018 phone uses the ST FTM5 driver at SPI11.0.
Android reported an input device named `fts` with 10 slots, X from 0 to
1079 and Y from 0 to 2399. The [test](touch.h) checks the specific controller,
the SPI path, the input ID and the axis ranges. It discovers the event number
at runtime. It consumes [Linux type B input reports](https://docs.kernel.org/input/multi-touch-protocol.html)
and stops on dropped events or out-of-range positions.

The stock driver runs a delayed firmware check at startup. The
[reference driver](https://android.googlesource.com/kernel/google-modules/touch/fts_touch/+/2a0089b3c7b9f1f1dbb52a1460a26621e50f61cf/ftm5_legacy/fts.c#5039)
skips the update when the file is absent and proceeds to sensing. The
tested kernel has no embedded firmware. The vendor ramdisk was inspected
for touch firmware, and the generic ramdisk contains only PID 1 and the
stock module. PID 1 checks for firmware paths and rejects device-tree
overrides that could change this behavior. It leaves phone storage unmounted.
No firmware or calibration command is sent by PID 1.

Follow the [recovery requirements](../../docs/recovery.md). A RAM boot can
still change hardware state. The touch window ends at about 26 seconds of
kernel uptime. The ordinary restart checks and independent 45-second timer
from the display test remain active.

## Host build and checks

On ARM64 Linux with Nix flakes, a C compiler, pkg-config and libdrm headers,
run these commands in the repository. The second command accepts an optional
merged Oriole DTB for additional checks with fdtget and Python 3.

```sh
nix build .#oriole-touch -o result-touch
sh devices/google-oriole/check-touch.sh
```

Keep extracted files in a private directory outside the repository and Nix
store. The stock vendor boot ramdisk supplies 59 modules used in this test.
The extra `ftm5.ko` is on the vendor DLKM image. Extract `vendor_dlkm.img`
from the nested image ZIP of the [verified factory kit](stock-recovery.md).
In the private directory, set `repo` to the absolute project path and run
the following with debugfs, Python 3 and lz4 installed.

```sh
umask 077
debugfs -R 'dump /lib/modules/ftm5.ko ftm5.ko' vendor_dlkm.img
python3 "$repo/devices/google-oriole/pack-touch.py" \
  "$repo/result-touch/initrd.lz4" ftm5.ko packed.lz4
```

The packer verifies the module hash and builds a new archive with only
`init` and `ftm5.ko`. Use `packed.lz4` as the generic ramdisk in the
[host packaging and QEMU procedure](handoff.md). Only QEMU gets the
concatenated vendor and generic ramdisks. No build step contacts a phone.
The host checks exercised target hits, release, retained coordinates,
two contacts, bounds, lost events and board mismatches. The packer rejected
a wrong module. QEMU checked file presence and the timed restart, then
rejected a test ramdisk missing the touch module in a separate run.

## Hardware result, 2026-12-12

One RAM boot with the unchanged stock kernel succeeded. The owner saw
the canvas respond and used up to four fingers. Linux reported **four
simultaneous contacts**, 1,584 reports containing contacts and mask 7
(all three targets). The controller exposes ten slots. Five or more
fingers, suspend/resume and extended use remain untested.

| Kernel uptime | Observation |
| ---: | --- |
| 0.666 s | FTM5 bound to SPI11.0 and input ranges matched. |
| 0.689 s | The touch canvas became active. |
| 1.725 s | The driver logged `firmware file not found. Bypassing update.` |
| 3.004 s | The first contact was drawn. |
| 26.058 s | PID 1 recorded the final counts. |
| 26.194 s | The Pixel restart handler requested a SoC reset. |

Both post-test reset records reported normal boot. See the
[Android return checks](inspection.md#touchscreen-test-2026-12-12).

| Artifact | SHA-256 |
| --- | --- |
| Stock FTM5 module | `c3e457b920e48e9cc231c25020b496ff49aa41d3916b23163a7e691f6652be8c` |
| Nix generic ramdisk | `780df48dbb0246e41e233bd49b873ddf4e923829952ce089dd6a16c1aaa92add` |
| 283,176-byte packed ramdisk | `d583d5159369b736d006ba3654861466693b4244101137a67ed07a9d6adfd55c` |
| 64 MiB temporary image | `2b37bafe2a8d86090ffa00072ea7e942510b24e1ab73c118e37754734b9fb56a` |
