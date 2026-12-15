#!/bin/sh
# RAM-only diagnostic. No block mounts, interactive shell or host commands.
export PATH=/bin:/sbin
mkdir -p /dev /proc /sys
mount -t devtmpfs devtmpfs /dev
mount -t proc proc /proc
mount -t sysfs sysfs /sys
if ( : >/dev/console ) 2>/dev/null; then
  exec </dev/null >/dev/console 2>&1
else
  exec </dev/null >/dev/kmsg 2>&1
fi

drivers='@drivers@'
compatible=$(tr '\000' '\n' </proc/device-tree/compatible | head -n 1)
echo "oriole probe: kernel $(uname -r), board $compatible"
case "$compatible" in
  linux,dummy-virt)
    # Check dependency resolution in the actual unpacked ramdisk.
    for driver in $drivers; do
      /sbin/modprobe -n "$driver" || { echo "unresolved: $driver"; poweroff -f; }
    done
    echo "oriole probe: QEMU reached init, skipping physical USB"
    ;;
  google,gs101-oriole)
    for driver in $drivers; do
      /sbin/modprobe "$driver" || echo "module failed: $driver"
    done
    # Send a fixed heartbeat only. A controller may take time to appear.
    for second in $(seq 1 30); do
      if [ -c /dev/ttyGS0 ]; then
        timeout 1 sh -c 'echo "oriole probe: init running" > /dev/ttyGS0'
      fi
      sleep 1
    done
    ;;
  *) echo "oriole probe: unknown board, skipping USB" ;;
esac
poweroff -f
while :; do sleep 60; done
