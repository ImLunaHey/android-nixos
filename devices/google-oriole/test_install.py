"""Negative tests for the offline planner. No phone, tools or firmware needed."""
import io
from pathlib import Path
import runpy
import struct
import unittest
import uuid

plan = runpy.run_path(str(Path(__file__).with_name("plan-install.py")))
identity = "a"*64
fsid = uuid.UUID("5291aa71-d6e8-4a82-b364-1ffd2efe9117")


def example():
    blocks = plan["USERDATA"] // 4096
    h = struct.pack("<I4H4I", 0xed26ff3a, 1, 0, 28, 12, 4096, blocks, 2, 0)
    blk = bytearray(4096)
    struct.pack_into("<I", blk, 1028, blocks)
    struct.pack_into("<I", blk, 1036, blocks - 1)
    blk[1048] = 2
    blk[1080:1082] = b"\x53\xef"
    blk[1128:1144] = fsid.bytes
    blk[1144:1156] = b"ORIOLE_STATE"
    return h + struct.pack("<2H2I", 0xcac1, 0, 1, 4108) + blk + struct.pack("<2H2I", 0xcac3, 0, blocks-1, 12)


class ReviewTests(unittest.TestCase):
    def test_identity_and_snapshot(self):
        values = dict(plan["EXPECTED"], **{"battery-soc": "80 %", "battery-voltage": "4200 mV"})
        def check(v, serial=identity):
            plan["hardware"]({"serial_digest": serial, "values": v}, identity)
        check(values)
        with self.assertRaises(ValueError):
            check(values, "b"*64)
        for key in values:
            with self.subTest(key=key), self.assertRaises(ValueError):
                check({**values, key: "unknown"})
        with self.assertRaises(ValueError):
            check({**values, "battery-soc": "79 %"})

    def test_slot_opt_in(self):
        assemble = runpy.run_path(str(Path(__file__).with_name("pack-installed.py")))["assemble"]
        enabled = b"Oriole slot A acknowledgment enabled"
        for stage, flag in ((enabled, False), (b"plain", True)):
            with self.assertRaisesRegex(ValueError, "slot policy mismatch"):
                assemble(b"", stage, None, b"test", str(fsid), allow_slot_success=flag)

    def test_boot_trial_isolation(self):
        assemble = runpy.run_path(str(Path(__file__).with_name("pack-installed.py")))["assemble"]
        for volume, flag in ((None, True), (str(fsid), False)):
            with self.assertRaisesRegex(ValueError, "Boot trial forbids"):
                assemble(b"", b"", None, b"test", volume, trial=True, allow_slot_success=flag)
        pack = runpy.run_path(str(Path(__file__).with_name("pack-interface.py")))["pack"]
        marker = b"Oriole installed boot trial"
        for stage, trial in ((marker, False), (b"ordinary", True),
                             (marker+b"/dev/oriole-data", True),
                             (marker+b"Oriole slot A acknowledgment enabled", True)):
            with self.assertRaisesRegex(ValueError, "dedicated installed trial"):
                pack(stage, b"", trial=trial, live=True)

    def test_automatic_fastboot_image_is_separate(self):
        assemble = runpy.run_path(str(Path(__file__).with_name("pack-installed.py")))["assemble"]
        automatic = b"Oriole automatic Fastboot RAM check"
        for stage, trial, auto in ((automatic, False, True), (automatic, True, False),
                                   (b"ordinary trial", True, True)):
            with self.assertRaisesRegex(ValueError, "Automatic Fastboot test"):
                assemble(b"", stage, None, b"test", None, trial=trial, return_check=auto)

    def test_ack_trial_isolation(self):
        assemble = runpy.run_path(str(Path(__file__).with_name("pack-installed.py")))["assemble"]
        stage = b"Oriole installed boot trial Oriole one-bit installed acknowledgment trial"
        nonce = b"a"*64 + b"\n"
        for archive, value, trial, automatic in (
                (stage, None, True, False), (stage, nonce[:-1], True, False),
                (stage, nonce, False, False), (stage, nonce, True, True),
                (b"Oriole installed boot trial", nonce, True, False)):
            with self.assertRaisesRegex(ValueError, "Acknowledgment trial requires"):
                assemble(b"", archive, None, b"test", None, trial=trial,
                         return_check=automatic, ack_nonce=value)
        for volume, paired in ((str(fsid), False), (None, True)):
            with self.assertRaisesRegex(ValueError, "Boot trial forbids"):
                assemble(b"", stage, None, b"test", volume, trial=True,
                         allow_slot_success=paired, ack_nonce=nonce)
        pack = runpy.run_path(str(Path(__file__).with_name("pack-interface.py")))["pack"]
        with self.assertRaisesRegex(ValueError, "Acknowledgment trial requires"):
            pack(stage, b"", trial=True, live=True)

    def test_persistence_check_isolation(self):
        assemble = runpy.run_path(str(Path(__file__).with_name("pack-installed.py")))["assemble"]
        marker = b"Oriole RAM persistence check"
        for stage, enabled, volume, flags in (
                (marker, False, str(fsid), {}), (b"plain", True, str(fsid), {}),
                (marker, True, None, {}),
                (marker, True, str(fsid), {"allow_slot_success": True}),
                (marker, True, str(fsid), {"trial": True}),
                (marker, True, str(fsid), {"return_check": True}),
                (marker, True, str(fsid), {"ack_nonce": b"a"*64 + b"\n"})):
            with self.subTest(flags=flags), self.assertRaisesRegex(ValueError, "RAM persistence"):
                assemble(b"", stage, None, b"test", volume, persistence_check=enabled, **flags)

    def test_sparse(self):
        def check(data):
            plan["sparse"](io.BytesIO(data), len(data), str(fsid))
        ok = example()
        check(ok)
        for offset in (0, 12, 16, 20, 28, 32, 36, 1068, 1120, 1168, 1184, -8, -4):
            changed = bytearray(ok)
            changed[offset] ^= 1
            with self.subTest(offset=offset), self.assertRaises((ValueError, struct.error)):
                check(changed)
        for data in (ok[:-1], ok + b"extra", b""):
            with self.assertRaises((ValueError, struct.error)):
                check(data)


if __name__ == "__main__":
    unittest.main()
