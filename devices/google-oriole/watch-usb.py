"""Observe a manually initiated RAM test on macOS. Never issue phone commands."""
import os
import plistlib
import re
import subprocess
import termios
import time
import tty

MARKER = b"ORIOLE-PID1-USB-V1"


def walk(nodes):
    for node in nodes:
        yield node
        yield from walk(node.get("IORegistryEntryChildren", []))


def sample(location=None):
    data = subprocess.check_output(
        ["ioreg", "-a", "-r", "-l", "-c", "IOUSBHostDevice"], timeout=3
    )
    roots = plistlib.loads(data)
    states, ports = set(), set()
    for node in walk(roots if isinstance(roots, list) else [roots]):
        if location is not None and node.get("locationID") != location:
            continue
        ids = node.get("idVendor"), node.get("idProduct")
        if ids == (0x18D1, 0x4EE0):
            states.add("Fastboot USB")
        elif ids[0] == 0x18D1:
            states.add("Google USB %04x" % ids[1])
        elif (ids == (0x0525, 0xA4A7)
              and node.get("USB Product Name") == "Oriole PID1 USB v1"
              and node.get("USB Serial Number") == "ORIOLEPROBE01"):
            states.add("Oriole PID1 USB v1")
            for child in walk([node]):
                port = child.get("IOCalloutDevice", "")
                if re.fullmatch(r"/dev/cu\.usbmodem[A-Za-z0-9_-]+", port):
                    ports.add(port)
    return sorted(states), sorted(ports)


def watch(seconds=75, location=None):
    start = time.monotonic()
    previous = None
    marker = False
    descriptor = False
    buf = b""
    fd = None
    opened_port = None

    def log(msg):
        print(f"+{time.monotonic()-start:.2f}s {msg}", flush=True)

    try:
        while time.monotonic() - start < seconds:
            states, ports = sample(location)
            if previous != (states, ports):
                log((", ".join(states) or "USB detached") +
                    (" with serial port" if ports else ""))
                previous = states, ports
            descriptor |= "Oriole PID1 USB v1" in states
            if fd is not None and (ports != [opened_port] or marker):
                os.close(fd)
                fd = None
                buf = b""
            if ports and len(ports) == 1 and not marker:
                try:
                    if fd is None:
                        fd = os.open(ports[0], os.O_RDONLY | os.O_NONBLOCK |
                                     os.O_NOCTTY | os.O_NOFOLLOW)
                        opened_port = ports[0]
                        tty.setraw(fd, termios.TCSANOW)
                    buf = (buf + os.read(fd, 512))[-1024:]
                    if MARKER + b"\r\n" in buf:
                        marker = True
                        log("Received ORIOLE-PID1-USB-V1")
                except BlockingIOError:
                    pass
                except (OSError, termios.error):
                    if fd is not None:
                        os.close(fd)
                        fd = None
                    buf = b""
            time.sleep(0.2)
    finally:
        if fd is not None:
            os.close(fd)
    log(f"descriptor={descriptor} heartbeat={marker}")
    return marker


if __name__ == "__main__":
    raise SystemExit(0 if watch() else 1)
