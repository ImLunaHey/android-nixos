"""Offline checks for the permanent stage 2 archive boundary."""
from pathlib import Path
import runpy
import base64
import tempfile
from types import SimpleNamespace
import unittest

here = Path(__file__).parent
pack = runpy.run_path(str(here / "pack-permanent.py"))
record = pack["record"]


class Permanent(unittest.TestCase):
    def test_opt_in(self):
        with self.assertRaisesRegex(ValueError, "opt-in"):
            pack["assemble"](SimpleNamespace(allow_slot_success=False))

    def test_separate_deployment_key(self):
        def key(byte):
            data = b"\0\0\0\x0bssh-ed25519\0\0\0 " + bytes([byte]) * 32
            return b"ssh-ed25519 " + base64.b64encode(data) + b"\n"

        with tempfile.TemporaryDirectory() as td:
            pairing = Path(td)
            for i, name in enumerate(("phone.pub", "client.pub")):
                (pairing / name).write_bytes(key(i))
            deploy = pairing / "deploy.pub"
            for data in (key(0), key(1), key(2) + key(3), b"not a public key"):
                deploy.write_bytes(data)
                with self.assertRaises(ValueError):
                    pack["signers"](deploy, pairing)
            deploy.write_bytes(key(2))
            self.assertEqual(pack["signers"](deploy, pairing), b"oriole " + key(2))

    def test_seed_is_pinned(self):
        digest = "1" * 64
        system = "/nix/store/" + "a" * 32 + "-nixos-system-oriole-test"
        template = (here / "local-start.sh").read_text()
        script = template.replace("@digest@", digest).replace("@system@", system).encode()
        ui = (b"\x7fELF\x02\x01" + bytes(12) + b"\xb7\0Permanent Oriole network ready live guard armed "
              b"Oriole installed state ready Oriole local system starting "
              b"Oriole slot A acknowledgment enabled /run/oriole-online")
        names = """. bin bin/busybox bin/curl bin/dropbear bin/wpa_supplicant etc etc/group
          etc/passwd etc/shells etc/ssl etc/ssl/certs etc/ssl/certs/ca-certificates.crt
          lib lib/firmware lib/firmware/regulatory.db lib/firmware/regulatory.db.p7s
          nix nix/store run tmp var var/empty var/run""".split()
        def archive(binary, loader):
            data = b"".join(record(i, name, 0o40755, b"") for i, name in enumerate(names))
            for name, payload in [("init", binary), ("local-start", loader)]:
                data += record(32, name, 0o120777, ("/nix/store/" + name).encode())
                data += record(33, "nix/store/" + name, 0o100555, payload)
            return data + record(0, "TRAILER!!!", 0, b"")
        data = archive(ui, script)
        self.assertEqual(pack["validate"](data, digest), system)
        for invalid, expected in ((data, "2" * 64), (archive(ui, script+b"\n"), digest),
                                  (archive(ui+b"/run/oriole-in", script), digest),
                                  (archive(ui.replace(b"slot A", b"slot B"), script), digest)):
            with self.assertRaises(ValueError):
                pack["validate"](invalid, expected)

    def test_shell_replaces_only_init(self):
        path = b"/nix/store/" + b"a"*32 + b"-oriole-ui-aarch64-unknown-linux-musl/bin/oriole-ui"
        original = (record(1, "init", 0o120777, path)
                    + record(2, path[1:].decode(), 0o100555, b"seed")
                    + record(3, "local-start", 0o100555, b"unchanged")
                    + record(0, "TRAILER!!!", 0, b""))
        shell = (b"\x7fELF\x02\x01" + bytes(12) + b"\xb7\0Permanent Oriole network ready "
                 b"/update-nonce pin-v1 /run/current-system/etc/oriole/layout "
                 b"Oriole local system starting Oriole slot A acknowledgment enabled "
                 b"Oriole installed state ready")
        updated = pack["with_shell"](original, shell)
        entries, count = pack["full"]["archive_entries"](updated, separate_store=False)
        self.assertEqual(count, 1)
        mode, a, b = entries["init"]
        self.assertEqual((mode, updated[a:b]), (0o100755, shell))
        self.assertIn(b"unchanged", updated)
        self.assertIn(b"seed", updated)
        for bad in (shell[1:], shell.replace(b"pin-v1", b""), shell + b"check-pin-XXXXXX"):
            with self.assertRaises(ValueError):
                pack["with_shell"](original, bad)
        with self.assertRaises(ValueError):
            pack["with_shell"](updated, shell)
