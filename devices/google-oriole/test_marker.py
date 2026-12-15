"""Offline tests of the Mac observer with synthetic USB events."""
import contextlib
import io
from pathlib import Path
import runpy
import unittest


watch = runpy.run_path(str(Path(__file__).with_name("watch-marker.py")))["watch"]
DEVICE = (0x4EE0, "fixture", 1)


class MarkerTest(unittest.TestCase):
    def run_trace(self, elapsed, end=DEVICE, step=0.25):
        now = 0

        def advance(_):
            nonlocal now
            now += step

        def read():
            if not now:
                return DEVICE
            return None if now < step + elapsed else end

        with contextlib.redirect_stdout(io.StringIO()):
            return watch(read, lambda: now, advance)

    def test_expected(self):
        self.assertEqual(self.run_trace(24), 24)

    def test_reject(self):
        for args in [(2,), (14.75,), (46,), (20, DEVICE, 2),
                     (20, (0x4EE7, "fixture", 1)), (20, (0x4EE0, "different", 1)),
                     (20, (0x4EE0, "fixture", 2))]:
            with self.subTest(args=args), self.assertRaises(ValueError):
                self.run_trace(*args)


if __name__ == "__main__":
    unittest.main()
