# Temporary WPA2 connection on Oriole

The optional `oriole-wifi-join` image starts with an empty network list
in wpa_supplicant. It uses the same [UK radio checks](wifi.md#uk-discovery)
as discovery. Use it only in the UK on the verified GB7N6 Pixel and with
a network you have permission to join.

Tap a WPA2 Personal network, enter its passphrase on the Pixel and tap
**Join**. Shift applies to one character. Cancel or leave the keyboard to
clear the entry. No credentials are required to build or package the
image. Do not paste a password into a build command, Nix expression or
kernel command line.

The interface accepts one connection attempt per RAM boot. It checks
the GB country again before selecting the network and upon authentication.
It requests RSN with WPA-PSK and CCMP. It supports visible printable ASCII
network names from the discovery page and 8–63 character printable ASCII
passphrases. Hidden, enterprise and WPA3-only networks are unsupported.

The [connection code](wifi-join.h) sends the passphrase through the local
wpa_supplicant control socket, clears its entry and command buffers, and
does not request a saved configuration. The manager holds session keys in
memory. Treat crash dumps and the vendor kernel console as private.
The access point can observe the phone's provisioned Wi-Fi address.

**Connected** requires confirmation of the selected SSID, WPA2 and CCMP
from the manager, a successful DHCP lease hook, a default route installation
and IPv4 address readback on wlan0. The address is shown on the phone.
This test makes no external connectivity request. It does not verify DNS
resolution or internet access. Use the separate [live network image](network.md)
for those checks and a paired SSH shell.

The session ends at 30 seconds of kernel uptime to allow for touchscreen
entry. The 35-second restart checks and independent 45-second fallback
remain in place. Android needs additional time to start.

## Building

Follow the [recovery requirements](../../docs/recovery.md) and use the
same private stock inputs as the [discovery build](wifi.md#host-build).
From the repository root on aarch64-linux build the public archive.

```sh
nix build .#oriole-wifi-join -o result-join
```

From the private directory with the matching modules and firmware, use
the absolute project path in `repo`.

```sh
umask 077
python3 "$repo/devices/google-oriole/pack-interface.py" \
  "$repo/result-join/initrd" ftm5.ko packed.lz4 --wifi-dir . --join
```

The packer rejects mixed discovery and join inputs. The join image adds
the BusyBox DHCP client and invokes a fixed handler in /init for wlan0.
Follow the [stock-kernel packaging checks](handoff.md) and
[QEMU procedure](interface.md#host-build) before a hardware test.

## Pixel test on 2026-12-12

The ARM64 build passed the keyboard, credential clearing, synthetic WPA2
control exchange, GB checks and DHCP validation tests. The discovery and
ordinary interface builds also passed. The private image passed the
stock-kernel QEMU boot and restart checks. QEMU did not exercise the radio.

The owner confirmed selecting the intended network on the GB7N6 Pixel.
The interface checked that wpa_supplicant authenticated to that selection.

| Kernel uptime | Result |
| ---: | --- |
| 7.37 s | Nearby networks available |
| 24.34 s | GB confirmed in firmware and Linux before the join request |
| 27.65 s | WPA2 Personal with CCMP authenticated and GB reconfirmed |
| 28.19 s | DHCP hook installed the default route and the UI read back the IPv4 address |
| 30.49 s | Ordinary restart requested |

The connection was brief. This test did not cover internet access,
sustained operation, lease renewal, roaming or automatic reconnection. See the
[stock Android return checks](inspection.md#wi-fi-connection-2026-12-12).

| Tested artefact | SHA-256 |
| --- | --- |
| Public stage-1 cpio | `644da5ed806df45491e184dffffb98207a5ef33a4535b3c6ed2a773080ee84fb` |
| Private ramdisk | `1c28d8a86f3de221ddbb9535f12ed28558defed4d598769fcbba058b97d29d78` |
| Temporary boot image | `acc157a280aa80c0065aa6b0cd8be5ac52f3930f80593d1801b0535f761fb6d5` |
