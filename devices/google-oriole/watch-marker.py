"""Passive macOS observer for oriole-marker. No ADB, Fastboot or serial commands."""
import plistlib
import subprocess
import sys
import time

FASTBOOT = 0x4EE0
MIN_GAP = 15.0
MAX_GAP = 45.0


def sample():
    data = subprocess.check_output(
        ["ioreg", "-a", "-p", "IOUSB", "-l", "-w", "0"], timeout=2
    )
    tree = plistlib.loads(data)
    nodes = tree if isinstance(tree, list) else [tree]
    matches = []
    while nodes:
        node = nodes.pop()
        nodes.extend(node.get("IORegistryEntryChildren", []))
        if node.get("idVendor") == 0x18D1:
            matches.append((node.get("idProduct"), node.get("USB Serial Number"),
                            node.get("locationID")))
    if len(matches) > 1:
        raise ValueError("Ambiguous Google USB devices")
    return matches[0] if matches else None


def watch(read=sample, clock=time.monotonic, pause=time.sleep):
    original = read()
    if not original or original[0] != FASTBOOT or not all(original[1:]):
        raise ValueError("Start with one identified Pixel in Fastboot")
    print("Watching for disconnect. No boot commands will be sent.", flush=True)
    start = last = clock()
    detached = None
    while True:
        pause(0.2)
        current = read()
        now = clock()
        if now - last > 1:
            raise ValueError("Observation interrupted")
        last = now
        if current is not None and current != original:
            raise ValueError("USB identity, port or mode changed")
        if detached is None:
            if now - start > 90:
                raise ValueError("No disconnect observed")
            if current is None:
                detached = now
                print("Fastboot disconnected.", flush=True)
            continue
        gap = now - detached
        if gap > MAX_GAP:
            raise ValueError("No timely return to Fastboot")
        if current is None:
            continue
        print(f"Same Fastboot device returned after {gap:.2f} seconds.")
        if gap < MIN_GAP:
            raise ValueError("Return was too early for the marker")
        print("Candidate only. Verify the bootloader entry reason and slot.")
        return gap


if __name__ == "__main__":
    try:
        watch()
    except (ValueError, OSError, subprocess.SubprocessError, plistlib.InvalidFileException) as exc:
        sys.exit(f"Inconclusive. {exc}")
