# Connected sleep and application windows on oriole

**Known wake fault.** The [installed Pixel reset during a display wake](../display-wake-reset.md).
This candidate shares the same panel transition. Its emulator results
leave that failure mode untested.

The installed shell layers [connected.patch](connected.patch) after the
PIN and saved Wi-Fi patches. This keeps the original signed deployment
ABI and the recovery selector unchanged. The older shell cannot parse the
new launcher actions. Install and verify the new boot image before switching
to a generation that names them. Keep the [stock recovery plan](../combined.md)
available. The tests below do not establish recovery after an interrupted
write.

## Wi-Fi and power

The original no-radio suspend controls are unchanged. Once the radio
starts, only the manual connected path can request a system sleep.
Display sleep remains separate and locks the screen. Do not expect the
phone to answer packets during firmware sleep.

On the verified GB7N6 build, stage 2 must be online, the boot slot must
already be successful, USB must be powering the phone and the battery
must be healthy and at least 80%. Close apps, stop SSH and wait for any
internet probe to finish. No switch or maintenance should be in progress.
The connection must have verified UK regulatory settings and more than
one minute remaining on the IPv4 lease.

1. **Power → Rehearse Wi-Fi sleep → Confirm rehearsal** selects the
   kernel core test for the stock five-second interval. The code checks
   the wake alarm and selected mode, restores normal test mode on return,
   and requires unchanged firmware counters and no new suspend failure.
2. Only a passing rehearsal enables **Deep sleep with Wi-Fi**. This
   requests one firmware sleep with an eight-second alarm. It checks the
   kernel success count, both GS101 power counters and early-wake count.
   It never enables automatic firmware sleep or wake on network traffic.
3. Unlock again and check Power. Both paths require the same carrier
   transition count, interface index, IPv4 address, mask and gateway,
   WPA2/CCMP association to the selected network, a valid lease and GB
   checks on resume. Check end-to-end service separately from Wi-Fi.
   A failed connected cycle blocks further attempts until a restart.

The phone can hang or reset. Preserve the existing watchdog, wakeup
counter handshake, USB exclusions and all seven idle-client checks.
Three clients are LWIS camera blocks. A future driver binding must be
reconciled with these checks before enabling both functions together.
Never force a second driver onto a bound client. A successful device
test alone cannot demonstrate firmware sleep or battery savings.

## Browser and Camera

The personal generation supplies two systemd socket services. The root
UI only connects while unlocked. It accepts 96 bytes of bounded title
text and 540 × 900 opaque pixel data, with no markup or executable
commands. A 256-byte request carries the operation, two little-endian
16-bit coordinates and a zero-terminated ASCII field. The hardware
loop handles partial reads without waiting on a browser. Home, screen
lock and a layout replacement drop the session.

The Pixel reported a single video class entry, v4l-touch0 (heatmap).
That is touch input. Its three device-tree sensor names were sensor-gn1,
sensor-imx355 and sensor-imx386. All three were unbound. The matching
CP1A.260305.018 vendor_dlkm contains lwis.ko with a custom ioctl interface
and module dependencies including stmvl53l1 and slc_pt. Loading that
module alone has no demonstrated path to a capture frame. The worker can
use an accessible video capture node supporting single-planar MJPEG
streaming. It does not load LWIS, program sensor registers, read calibration
or power up the focus hardware. The next onboard-camera milestone is
a native, documented path from one sensor through CSI to a buffer.

## Offline results for the December 13 build

The ARM64 renderer checks covered the two new launcher targets, lock and
socket teardown, partial frames, the two-step power menu and changed carrier
counts. The app tests checked address handling, frame sizes, rejection of
touch as a camera and a synthetic JPEG saved in a temporary directory.
A separate ARM64 guest ran Firefox on Xvfb with an offline JavaScript page.
The test exercised click, key and scroll handlers by checking returned pixel
colours. This did not use a real camera or network.

The 64 MiB candidate SHA-256 is
`4f42a88cbbc2bc3c772feb4095c63d2ee0f38e271111d24f027d7a99e18f0cfc`.
The emulator used the paired seed volume and a synthetic slot. It saved and
restored the drawing and Nix profile, acknowledged A once, rejected an
incorrect volume before mounting it and selected the recovery route.
These checks do not exercise the phone's PCIe, camera or firmware suspend.
