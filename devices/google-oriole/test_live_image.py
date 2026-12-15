"""Reject raw mkbootimg output, padding alone and installed boot images."""
from pathlib import Path
import runpy
import tempfile
import unittest

live = runpy.run_path(str(Path(__file__).with_name("verify-live.py")))


class LiveImageTests(unittest.TestCase):
    def test_reject_before_avbtool(self):
        with tempfile.TemporaryDirectory() as directory:
            image = Path(directory) / "boot.img"
            with image.open("wb") as f:
                f.write(b"ANDROID!")
                f.seek(40)
                f.write(b"\x04\0\0\0rdinit=/oriole-entry")
            with self.assertRaisesRegex(ValueError, "64 MiB"):
                live["verify"](image, "", None)
            with image.open("r+b") as f:
                f.truncate(live["SIZE"])
            with self.assertRaisesRegex(ValueError, "missing AVB"):
                live["verify"](image, "", None)
            with image.open("r+b") as f:
                f.seek(-64, 2)
                f.write(b"AVBf")
            with self.assertRaisesRegex(ValueError, "rdinit=/init"):
                live["verify"](image, "", None)
