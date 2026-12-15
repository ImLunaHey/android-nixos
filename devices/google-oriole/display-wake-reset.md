# Pixel 6 display wake reset, 13 December 2026

**The Exynos display driver requested an emergency reboot after a display
DMA deadlock.** On the installed GB7N6 with CP1A.260305.018 firmware and
the saved Wi-Fi shell, this happened on the sixth recorded display wake.
The bootloader reported an APC watchdog reset. The saved kernel trace
identifies the driver that requested it. Extending the UI watchdog timeout
would leave this failure path intact.

The browser, camera and connected-suspend candidate had never run on the
Pixel. It shares the affected [panel transition](panel-sleep.h#L56). The
offline tests of that candidate do not cover this hardware failure.

## Timeline

Times are seconds since the previous kernel started. The display driver
printed a history during the fault. Entries in the first two rows use
the embedded event time, not the later time when the history was printed.

| Uptime | Evidence |
| ---: | --- |
| 1189.548553 | Last display controller frame completion in the captured history. |
| 1194.777424–1194.777728 | Display hardware entered hibernation. The serial interface and display controller runtime-suspended. |
| 1824.295969 | Last battery sample before the fault, 86.7%, 27.2 °C, wired input offline. The cable state at the instant of failure is unknown. |
| 1870.420195 | The shell reported that the display was inactive after setting DRM `ACTIVE=0`. |
| 1871.867698 | Wake commit on the primary display. The controller had entered hibernation 677 seconds earlier. |
| 1871.868954–1871.872048 | Two kernel warnings in `decon_enable+0x90` and `dsim_encoder_enable+0x2d8`, including an unexpected serial interface state of 1. |
| 1871.884490 | A frame started. No corresponding frame completion appears before the fault. |
| 1871.885205 | The shell read back the expected active display and framebuffer. |
| 1871.935614 | The driver reported an input DMA deadlock, 50.409 ms after readback. |
| 1871.936689 | The debug snapshot named the display interrupt handler as the watchdog caller and recorded `dpp[0] deadlock in decon[0]`. |

The next loader recorded the same deadlock message, reset status 0x1,
reason 0xcbca and normal boot mode. There is no evidence of a requested
Fastboot transition in the failure sequence. The prior five display-off
intervals were about 2.04, 410.30, 6.90, 209.19 and 158.73 seconds. The
last one was 1.47 seconds. That short interval alone cannot establish a
timing threshold. The saved history does not cover the internals of all
five earlier wakes.

## Driver evidence and remaining uncertainty

The stock `exynos-drm.ko` used for comparison had SHA-256
`6f81304b725204a589519e9583953ef33a7e1c2d9acf89ccab9af588219201d7`.
In this binary, the call immediately before the recorded return address
`dma_irq_handler+0x200` resolves to `dbg_snapshot_emergency_reboot`.
Both warning offsets also match the binary. The
[Google display interrupt handler](https://android.googlesource.com/kernel/google-modules/display/samsung/+/7c85852984eab7b41d30f004d555a18a75d36d5f/exynos_drm_dpp.c)
shows this explicit recovery action on a command-mode display deadlock.

The leading explanation is a mismatch between the display hardware's
self-refresh state and the software state used to wake it. The shell
changes `ACTIVE` while keeping the mode allocated. The
[controller disable decision](https://android.googlesource.com/kernel/google-modules/display/samsung/+/7c85852984eab7b41d30f004d555a18a75d36d5f/exynos_drm_crtc.c)
can skip a full disable when leaving self-refresh with the mode still
enabled. The [controller wake check](https://android.googlesource.com/kernel/google-modules/display/samsung/+/7c85852984eab7b41d30f004d555a18a75d36d5f/exynos_drm_decon.c)
and [serial interface wake check](https://android.googlesource.com/kernel/google-modules/display/samsung/+/7c85852984eab7b41d30f004d555a18a75d36d5f/exynos_drm_dsim.c)
both warn on unexpected transitions. The dump shows a controller resume
without a matching serial interface resume in the captured window.
The exact prior DRM state and the input that initiated wake were not
recorded. Display hibernation is separate from system suspend.

## Display-only correction

The launcher can handle a release before the regular app's contact history
is updated. A subsequent sleep could therefore wait for an already released
finger while the last screen remained visible. This is one reproducible way
to get a long idle interval. The crash record cannot identify the original
gesture. The [updated sleep path](live.md#display-sleep) clears that stale
state, masks held input and verifies the black frame and first wake frame
using the controller's frame interrupts and runtime power state. It uses no
force-wake sysfs writes or changes to the watchdog.

The [launcher regression](shell/check-shell.h) uses the installed layout.
Opening System and tapping Home left a stale active contact in the old
shell. The same sequence passed on the revised shell, including a wake
tap over a PIN key that entered no digit. The separate installed-test
build was based on a byte-identical rebuild of the Wi-Fi reconnect UI
before applying the display patch. It excludes the later app changes.

The [host tests](wake/check-frame.h) cover rejected transitions, a held
contact through hibernation, mismatched IRQ lines, a stuck runtime state
and a wake with the right DRM properties but no completed frame. The
emulator can validate the service and guard but has no GS101 display.

To exercise self-refresh in a supervised RAM session, wait for the mint
Power dot. Hold Sleep display for about ten seconds, then release. After
the display is off, try a single tap, then use the side button if needed.
Return to Home and check for “Idle wake verified”. That marker requires
both display devices to have been runtime-suspended before the final
black flip, plus successful completion on wake. Also try a short sleep
and automatic sleep after 60 seconds. Keep system suspend separate.

## Collection and restoration

A temporary signed generation read the previous kernel console through
[ramoops](https://docs.kernel.org/admin-guide/ramoops.html). The helper
filtered the report on the phone. One console record was present and
there was no separate kernel crash record. The original generation,
boot ID, layout and UI and Tailscale process IDs matched after switching
back. The report service and its runtime directory were gone. The
diagnostic generation remains in Nix history and is now the previous
switch target. Its collector is scoped to the boot being investigated.
No boot image, slot flag or crash record was changed by the diagnostic.

## Offline validation on 13 December 2026

The stage-1 RAM image passed the stock-kernel QEMU startup, alarm,
heartbeat timeout and ordinary restart checks. The display-only shell
was built by applying the same wake overlay to the installed reconnect
sources, without the pending connected-app changes. Its original
renderer SHA-256 was
`239f74aa929b7928bdd44fee273737ada77c551ab66d3bafd0dff40e3d707160`.
The candidate renderer SHA-256 was
`3963e71f85f0b643a99c64cc2a82bee1afcad4e78cec8ee8cd1985d0d2464871`.

In the permanent shell lab the original synthetic volume booted twice.
The drawing, ink, Nix profile and home files persisted. The second boot
observed the simulated slot acknowledgment without repeating the write.
The wrong-volume refusal and vendor recovery selection also passed.
These results cover simulation only.

## First RAM attempt on 13 December 2026

The Mac sent one temporary image at 90% charge. Fastboot acknowledged
the transfer and boot, then the same Pixel was observed in Fastboot with
entry reason `reboot bootloader`. Both slots retained their original flags.
The host issued an ordinary reboot. There was no flash or slot change.

The owner reported that a tap did not wake the display, the side button
woke it and Home showed **Idle wake verified**. The test archive contains
that message and the installed Wi-Fi reconnect renderer does not. It
requires both display devices to have been runtime-suspended before the
black flip and new frame completions for both that flip and wake. This
confirms one successful idle wake. Keep true display-off and use the
side button. The test does not establish long-term stability.

The USB observations did not capture the timing of the transition back
to Fastboot. Its cause remains unknown. Neither the screen report nor
the bootloader entry reason establishes whether a later wake failed.

The first file was the 36,708,352-byte raw mkbootimg output. It lacked
the AVB footer used by the previous working display session. This is a
packaging discrepancy. The owner's observation rules out assuming the
missing footer prevented the UI from starting.
The [revised packaging check](verify-live.py) rejects this exact file
and accepts the earlier working image and a corrected 64 MiB package
with the same kernel and generic ramdisk as the tested QEMU inputs.

| RAM artifact | SHA-256 |
| --- | --- |
| First attempt, retired | `cc1d12b7fa0777154ac09afff89dbeba0564d9e92c4e6ce8ca13de6f69442df7` |
| Generic ramdisk | `915f259ac347064dd8b2e2b2aa5efd0812c8c3d3ac2a73d65e60e0f19a447dd3` |
| Repackaged for RAM testing | `cbc336884aa1afd438479d82b00516c78f6013e753cc6d291ec650d80def51a8` |
