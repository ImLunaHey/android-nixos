"""Exercise the USB observer without opening any phone or Mac serial device."""
import contextlib
import io
import os
from pathlib import Path
import plistlib
import pty
import runpy
import unittest
from unittest.mock import patch


observer = runpy.run_path(str(Path(__file__).with_name("watch-usb.py")))
port = "/dev/cu.usbmodemTest"
device = {
    "idVendor": 0x0525, "idProduct": 0xA4A7, "locationID": 7,
    "USB Product Name": "Oriole PID1 USB v1", "USB Serial Number": "ORIOLEPROBE01",
    "IORegistryEntryChildren": [{"IOCalloutDevice": port}],
}


class UsbTest(unittest.TestCase):
    def test_device_and_port(self):
        for key, value in [("locationID", 8), ("USB Serial Number", "other"),
                           ("idProduct", 0), ("USB Product Name", "other")]:
            data = plistlib.dumps([{**device, key: value}])
            with self.subTest(key=key), patch("subprocess.check_output", return_value=data):
                self.assertEqual(observer["sample"](7), ([], []))

    def test_heartbeat(self):
        for detach in [False, True]:
            with self.subTest(detach=detach):
                self.assertEqual(self.run_trace(detach), not detach)

    def run_trace(self, detach):
        # Send two halves through a real serial line discipline. The observer
        # must never assemble one heartbeat across two connections.
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        os.set_blocking(slave, False)
        attached = plistlib.dumps([device])
        samples = [attached, attached, plistlib.dumps([]) if detach else attached, attached]
        chunks = iter([b"ORIOLE-PID1-", b"", b"USB-V1\r\n", b""])
        tick = 0

        def advance(_):
            nonlocal tick
            tick += 1
            os.write(master, next(chunks))

        with patch("subprocess.check_output", side_effect=samples), \
             patch("os.open", side_effect=lambda path, flags: os.dup(slave)) as opened, \
             patch("time.sleep", side_effect=advance), \
             patch("time.monotonic", side_effect=lambda: tick), \
             contextlib.redirect_stdout(io.StringIO()):
            result = observer["watch"](4, location=7)
            self.assertEqual(opened.call_args.args[0], port)
            return result


if __name__ == "__main__":
    unittest.main()
