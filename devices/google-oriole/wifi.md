# Pixel 6 Wi-Fi discovery

For the separate connection image and on-device password entry, see
[Temporary WPA2 connection](wifi-join.md).

The optional `oriole-wifi` build opens a Wi-Fi page in the
[NixOS stage-1 interface](interface.md). A tap on Wi-Fi from Home
reopens it. Signal levels are in dBm. More cycles through additional
results and Scan again requests another scan. The normal
`oriole-interface` build leaves the radio alone.

Use this image only while physically in the United Kingdom. The
[GB check](#uk-discovery) is specific to this driver and location.
It is separate from the board-specific ROW calibration.
No saved networks, credentials, association,
DHCP or internet check are configured. Discovery does not establish that
the phone can join a network. The UI shows up to 36 distinct printable
ASCII names, omitting hidden names and escaped bytes. The application
reports milestones without network names or addresses. Treat the complete
kernel console as private because it includes vendor driver messages.

## Host build

Read the [recovery requirements](../../docs/recovery.md). Build the
public stage-1 archive from the repository root on aarch64-linux.

```sh
nix build .#oriole-wifi -o result-wifi
```

Keep the verified CP1A.260305.018 images and extracted files outside
the source tree and Nix store. Use a private directory containing
[ftm5.ko](touch.md#host-build-and-checks) and these exact files from
the stock images, using their basenames.

| Source | Required files |
| --- | --- |
| vendor_dlkm | rfkill.ko, cfg80211.ko, bcmdhd4389.ko |
| vendor | fw_bcmdhd.bin, bcmdhd.cal_ROW, bcmdhd_clm.blob_ROW |

With `repo` set to the absolute project directory, assemble the private
ramdisk in that directory of extracted files.

```sh
umask 077
python3 "$repo/devices/google-oriole/pack-interface.py" \
  "$repo/result-wifi/initrd" ftm5.ko packed.lz4 --wifi-dir .
```

The packer checks the hashes and legacy LZ4 round trip. Follow the
[image checks](handoff.md) and [QEMU procedure](interface.md#host-build).
Look for `QEMU checked Wi-Fi files only`, the NixOS stage-1 service and
an ordinary restart. QEMU checks file availability only. Host tests
exercise input parsing and the touchscreen with synthetic networks.

## Device scope

The [radio code](wifi.h) checks for GB7N6, the GS101 channel 1 PCIe
host, its WLAN node and a bootloader-provided address property. Google's
[driver source](https://android.googlesource.com/kernel/google-modules/wlan/bcmdhd/bcm4389/+/de86f6ec77fd3ea86aba02b8c045a4f9fac69732/dhd_custom_google.c#156)
maps this SKU to ROW and reads the device's own address. The PCIe
driver can probe both controllers. This test does not load a modem stack.
The firmware runs on the Broadcom device. The userspace manager comes
from Nixpkgs. No Android Wi-Fi service or persistent filesystem is used.

## Initial discovery test on 2026-12-12

The public ARM64 build passed the interaction tests. The host packer
rejected mismatched build types and all six incorrect Wi-Fi payload
hashes tested individually. The assembled image passed QEMU and one
temporary boot on the GB7N6 Pixel. Times below are kernel uptime.

| Seconds | Evidence |
| ---: | --- |
| 1.87 | Wi-Fi PCIe host bound |
| 2.20 | BCM4389 modules loaded and wlan0 registered |
| 2.54 | DHD selected fw_bcmdhd.bin and bcmdhd.cal_ROW |
| 3.46 | bcmdhd_clm.blob_ROW download succeeded |
| 3.77 | Manager responded and accepted the scan request |
| 7.85 | Driver signalled scan completion |
| 7.91 | Interface parsed results |
| 26.43 | Ordinary restart requested |

The owner saw nearby networks with signal levels and recognised their
own network. This first boot tested only the automatic scan.
See the [return to stock Android](inspection.md#wi-fi-discovery-2026-12-12).

### Country check

Stock Android reported GB. The initial build used only `country=GB` in
wpa_supplicant. During that RAM boot the firmware logged a US
country event immediately after CLM download. The log did not confirm a
subsequent GB event. The region during that first scan remains unknown.
The [driver's regulatory notifier](https://android.googlesource.com/kernel/google-modules/wlan/bcmdhd/bcm4389/+/de86f6ec77fd3ea86aba02b8c045a4f9fac69732/wl_cfg80211.c#11755)
is conditional. The module also contains a separate
[vendor country handler](https://android.googlesource.com/kernel/google-modules/wlan/bcmdhd/bcm4389/+/de86f6ec77fd3ea86aba02b8c045a4f9fac69732/wl_cfgvendor.c#534).
Check the effective country in both firmware and cfg80211 before
enabling active scans or association. The UI only asks for passive
discovery. Over-the-air traffic was not independently measured.

| Tested artefact | SHA-256 |
| --- | --- |
| Public stage-1 cpio | `e7fc52421ee4141f139b6c7afa1a54530523b544490bbbece3ea21dd11114b64` |
| Private ramdisk | `3fb9ffc8a2f1a0a51e88f7fbe121962acee187346106b5a03a9fec171ba03de4` |
| Temporary boot image | `3ed5f96e5e78c0af6926ffb2da7f1cb4b5d681bfda232a762d2c71cf8827a2f5` |

## UK discovery

The [region code](wifi-region.h) resolves the wireless device associated
with wlan0 after wpa_supplicant is ready. It sends the Google
[set-country command](https://android.googlesource.com/kernel/google-modules/wlan/bcmdhd/bcm4389/+/de86f6ec77fd3ea86aba02b8c045a4f9fac69732/wl_cfgvendor.c#534)
over nl80211 using the
[driver's vendor attributes](https://android.googlesource.com/kernel/google-modules/wlan/bcmdhd/bcm4389/+/de86f6ec77fd3ea86aba02b8c045a4f9fac69732/wl_cfgvendor.h#748).
The only country sent is GB. The stock firmware, calibration and channel
rules stay intact.

The driver can [update the Linux radio asynchronously](https://android.googlesource.com/kernel/google-modules/wlan/bcmdhd/bcm4389/+/de86f6ec77fd3ea86aba02b8c045a4f9fac69732/wl_cfg80211.c#11657).
The interface allows four checks at half-second intervals. It requires
both of these results before requesting passive discovery.

- A read of the firmware's `country` variable through the
  [Broadcom query interface](https://android.googlesource.com/kernel/google-modules/wlan/bcmdhd/bcm4389/+/de86f6ec77fd3ea86aba02b8c045a4f9fac69732/dhd_linux.c#6200)
  returns GB for both abbreviation and country code with a valid revision.
- Linux `NL80211_CMD_GET_REG` returns GB and the matching wireless device
  index (wiphy). A global country without a device index is insufficient.

The app repeats the checks before showing results and on each rescan.
If verification fails it clears results and displays **GB unconfirmed -
scan off**. The checks run again from scratch on the next RAM boot.
The host tests exercise message encoding, mismatched firmware fields,
unexpected radio indices, global-only replies and the blocked scan path.

### UK test on 2026-12-12

The revised ARM64 image passed the host tests and stock-kernel QEMU
restart check. One temporary boot on the same Pixel produced the
following sequence, measured in seconds of kernel uptime.

| Seconds | Radio and interface evidence |
| ---: | --- |
| 3.432 | Firmware reported its startup country US |
| 3.740 | Firmware reported a change to GB |
| 3.793 | Driver reported GB revision 0 |
| 4.281 | Firmware and Linux both returned GB before the first scan request |
| 7.045 | Driver reported scan complete |
| 7.385 | Both checks passed again and the UI found networks |
| 16.896 | Both checks passed before the second scan request |
| 17.267 | Both checks passed and the UI read cached results |
| 19.640 | Driver reported the second scan complete |
| 26.353 | Ordinary restart requested |

The firmware's startup country still appears briefly. The interface
waited for GB before both scan requests. Scan again can show cached
results before the new scan completes. No network was configured.
These checks establish the reported country during this test. They do
not independently measure radio traffic, transmit power or channel use.

| Tested UK artefact | SHA-256 |
| --- | --- |
| Public stage-1 cpio | `a538cc9bdaa21c1076df3560eae1e8da0e222bc257e11e07575eda649d85c18d` |
| Private ramdisk | `bff97b99b61da81a177b4d693e7b53e37b5ba2b1f455d4ff6d5cea007e2e1419` |
| Temporary boot image | `fa0a937ddcb0bf23db3941d9ce31d155b53e5bb34d37e46e0da94c9f62682698` |
