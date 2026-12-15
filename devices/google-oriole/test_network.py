"""Offline checks for the optional live SSH pairing archive."""
import base64
from pathlib import Path
import runpy
import tempfile
import unittest

packer = runpy.run_path(str(Path(__file__).with_name("pack-interface.py")))
algorithm = b"\x00\x00\x00\x0bssh-ed25519"


def public(value):
    blob = algorithm + b"\0\0\0 " + value
    return b"ssh-ed25519 " + base64.b64encode(blob) + b" comment\n"


class Pairing(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = path = Path(tmp.name)
        self.key = path / "phone.key"
        self.key.write_bytes(algorithm + b"\0\0\0@" + b"x"*32 + b"a"*32)
        self.key.chmod(0o600)
        (path / "client.pub").write_bytes(public(b"b"*32))
        (path / "phone.pub").write_bytes(public(b"a"*32))
        (path / "client").write_bytes(b"never-copy-this")

    def test_key_selection(self):
        data = packer["ssh_pair"](self.path)
        self.assertIn(self.key.read_bytes(), data)
        self.assertIn(public(b"b"*32).split()[1], data)
        self.assertNotIn(b"comment", data)
        self.assertNotIn(b"never-copy-this", data)

    def test_reject_bad_permissions(self):
        self.key.chmod(0o644)
        self.assertRaises(ValueError, packer["ssh_pair"], self.path)

    def test_reject_wrong_pin(self):
        (self.path / "phone.pub").write_bytes(public(b"c"*32))
        self.assertRaises(ValueError, packer["ssh_pair"], self.path)

    def test_reject_extra_or_reused_key(self):
        for value in [public(b"a"*32), public(b"b"*32)*2]:
            (self.path / "client.pub").write_bytes(value)
            self.assertRaises(ValueError, packer["ssh_pair"], self.path)

    def test_no_pairing_for_other_images(self):
        self.assertRaisesRegex(ValueError, "dedicated live", packer["pack"],
                               b"", b"", join=True, live=True, pairing=self.path)
        self.assertRaisesRegex(ValueError, "dedicated live", packer["pack"],
                               b"Live network tools ready", b"", join=True, live=True)

    def test_update_cannot_mix_with_other_profiles(self):
        assemble = runpy.run_path(str(Path(__file__).with_name("pack-installed.py")))["assemble"]
        marker = b"Installed network update ready"
        valid = dict(pairing=self.path, update_nonce=b"1"*64+b"\n", allow_slot_success=True)
        for change in [dict(update_nonce=None), dict(update_nonce=b"1234"), dict(pairing=None),
                       dict(trial=True), dict(allow_slot_success=False), dict(persistence_check=True)]:
            with self.subTest(change=change):
                self.assertRaisesRegex(ValueError, "Network update", assemble, b"", marker, None,
                                       b"", "volume", **(valid | change))
        self.assertRaisesRegex(ValueError, "Network update", assemble, b"", marker, None,
                               b"", None, **valid)
        self.assertRaisesRegex(ValueError, "Network update", assemble, b"", b"live", None,
                               b"", "volume", **valid)
        for stage, installed in [(marker, False), (b"Live network tools ready", True),
                                 (marker + b"Live network tools ready", True)]:
            self.assertRaisesRegex(ValueError, "dedicated live", packer["pack"], stage,
                                   b"", join=True, live=True, installed=installed, pairing=self.path)
