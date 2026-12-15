import runpy
import unittest
from pathlib import Path

here = Path(__file__).parent
pack = runpy.run_path(str(here / "pack-full.py"))
console = runpy.run_path(str(here / "check-full.py"))


class FullTests(unittest.TestCase):
    def test_console(self):
        steps = console["STEPS"]
        console["check"]("\n".join(steps))
        for marker in steps:
            with self.assertRaises(ValueError):
                console["check"]("\n".join(s for s in steps if s != marker))
        for extra in ("Failed to start unit", "systemd-udevd[101]", "Kernel panic"):
            with self.assertRaises(ValueError):
                console["check"](extra + "\n".join(steps))

    def test_transfer(self):
        log = "\n".join(console["TRANSFER_STEPS"] + (console["STEPS"][12],))
        console["check"](log, split=True)
        for altered in (log.replace("payload.tar.gz: OK", "payload.tar.gz: FAILED"),
                        log + "NixOS upload rejected", log.replace("Trusted: 0", "Trusted: 1")):
            with self.assertRaises(ValueError):
                console["check"](altered, split=True)

    def test_archive_boundary(self):
        rec = pack["record"]
        first = rec(1, "init", 0o100755, b"test") + rec(0, "TRAILER!!!", 0, b"")
        for bad in ("init", "lab", "etc/phone.key", "nix/store/../bad", "nix/store/test.ko"):
            with self.assertRaisesRegex(ValueError, "Unsafe archive entry"):
                pack["validate"](first + rec(2, bad, 0o100444, b"bad"))

    def test_truncated(self):
        with self.assertRaises(ValueError):
            pack["validate"](pack["record"](1, "init", 0o100755, b"test")[:-3])
