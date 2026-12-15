"""Pair a private installed stage-2 bootstrap to its seed and device. Offline only."""
import argparse
import base64
import hashlib
import os
from pathlib import Path
import re
import runpy
import subprocess
import uuid

here = Path(__file__).parent
full = runpy.run_path(str(here / "pack-full.py"))
nested = runpy.run_path(str(here / "pack-installed.py"))["nested"]
record = full["record"]
SELECTOR = "b7ac7a6fc1eac9226a480d1b130c65a33c871fe630d5c45d4156cac0c3000b33"


def validate(data, digest):
    entries, n = full["archive_entries"](data, separate_store=False)
    expected = {".", "bin", "bin/busybox", "bin/curl", "bin/dropbear", "bin/wpa_supplicant",
                "etc", "etc/group", "etc/passwd", "etc/shells", "etc/ssl", "etc/ssl/certs",
                "etc/ssl/certs/ca-certificates.crt", "init", "lib", "lib/firmware",
                "lib/firmware/regulatory.db", "lib/firmware/regulatory.db.p7s", "local-start",
                "nix", "nix/store", "run", "tmp", "var", "var/empty", "var/run"}
    if n != 1 or {x for x in entries if not x.startswith("nix/store/")} != expected:
        raise ValueError("Unexpected bootstrap layout")

    def read(name):
        mode, a, b = entries[name]
        path = data[a:b].decode()
        if mode >> 12 != 10 or not path.startswith("/nix/store/"):
            raise ValueError("Expected a store link")
        mode, a, b = entries[path[1:]]
        if mode >> 12 != 8:
            raise ValueError("Expected a store file")
        return data[a:b]

    ui = read("init")
    if (not ui.startswith(b"\x7fELF\x02\x01") or ui[18:20] != b"\xb7\0"
            or not all(x in ui for x in (b"Permanent Oriole network ready", b"live guard armed",
                                         b"Oriole installed state ready", b"Oriole local system starting",
                                         b"Oriole slot A acknowledgment enabled", b"/run/oriole-online"))
            or any(x in ui for x in (b"waiting for pinned NixOS payload", b"/update-nonce",
                                     b"Oriole installed boot trial", b"/run/oriole-in"))):
        raise ValueError("Unexpected installed UI")
    script = read("local-start").decode()
    match = re.search(r"/nix/store/[a-z0-9]{32}-nixos-system-oriole-[a-zA-Z0-9.\-]+(?=/init)", script)
    template = (here / "local-start.sh").read_text()
    if not match or script != template.replace("@digest@", digest).replace("@system@", match[0]):
        raise ValueError("Incorrect seed or activation script")
    return match[0]


def signers(key, pairing):
    if key.is_symlink() or not key.is_file() or key.stat().st_size > 512:
        raise ValueError("Expected a public deployment key")
    text = key.read_bytes()
    fields = text.split()
    if len(text.splitlines()) != 1 or len(fields) < 2 or fields[0] != b"ssh-ed25519":
        raise ValueError("Expected one Ed25519 public deployment key")
    raw = base64.b64decode(fields[1], validate=True)
    if len(raw) != 51 or not raw.startswith(b"\x00\x00\x00\x0bssh-ed25519\x00\x00\x00 "):
        raise ValueError("Invalid Ed25519 key")
    for name in ("phone.pub", "client.pub"):
        if raw == base64.b64decode((pairing / name).read_bytes().split()[1], validate=True):
            raise ValueError("Deployment requires a separate key")
    return b"oriole ssh-ed25519 " + base64.b64encode(raw) + b"\n"


def with_shell(public, ui):
    # Keep the old store and the bootstrap ABI rooted. Replace just the
    # /init symlink with a standalone ELF that survives the stage 2 bind.
    entries, count = full["archive_entries"](public, separate_store=False)
    mode, start, end = entries["init"]
    offset = start - 116  # newc header and the padded name "init"
    if (count != 1 or mode >> 12 != 10 or public[offset:offset+6] != b"070701"
            or public[offset+110:offset+115] != b"init\0"
            or not re.fullmatch(rb"/nix/store/[a-z0-9]{32}-oriole-ui[^/]*/bin/oriole-ui", public[start:end])):
        raise ValueError("Invalid permanent seed init")
    markers = (b"Permanent Oriole network ready", b"/update-nonce", b"pin-v1",
               b"/run/current-system/etc/oriole/layout", b"Oriole local system starting",
               b"Oriole slot A acknowledgment enabled", b"Oriole installed state ready")
    if (ui[:6] != b"\x7fELF\x02\x01" or ui[18:20] != b"\xb7\0" or len(ui) > 4*1024*1024
            or not all(m in ui for m in markers) or b"check-pin-XXXXXX" in ui):
        raise ValueError("Expected the ARM64 permanent shell update")
    result = public[:offset] + record(0x700001, "init", 0o100755, ui) + public[(end+3)&~3:]
    after, n = full["archive_entries"](result, separate_store=False)
    if n != count or entries.keys() != after.keys():
        raise ValueError("Unexpected shell archive changes")
    for name, (mode, a, b) in entries.items():
        new_mode, c, d = after[name]
        if name != "init" and (mode != new_mode or public[a:b] != result[c:d]):
            raise ValueError("Modified bootstrap dependency")
    return result


def assemble(args):
    if not args.allow_slot_success:
        raise ValueError("Installed image requires explicit opt-in")
    entry = args.entry.read_bytes()
    device = args.device.read_bytes().strip()
    if hashlib.sha256(entry).hexdigest() != SELECTOR or not re.fullmatch(rb"[a-zA-Z0-9]{8,32}", device):
        raise ValueError("Unexpected selector or identity")
    if args.uuid.version != 4:
        raise ValueError("Expected random volume identity")
    public = args.early.read_bytes()
    with args.seed.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    print(validate(public, digest))
    shell, nonce = getattr(args, "shell", None), getattr(args, "update_nonce", None)
    if shell or nonce:
        if not (shell and nonce and args.deploy_public):
            raise ValueError("Shell updates require a nonce, UI and deployment signer")
        nonce = nonce.read_bytes()
        if not re.fullmatch(rb"[a-f0-9]{64}\n", nonce):
            raise ValueError("Invalid shell update nonce")
        public = with_shell(public, shell.read_bytes())
    data = nested(public + full["private_archive"](args.drivers, args.pairing, include_etc=False), permanent=True)
    data += record(2, "oriole/device", 0o100400, device)
    data += record(3, "oriole/state-uuid", 0o100400, args.uuid.bytes)
    if shell:
        data += record(6, "oriole/update-nonce", 0o100400, nonce)
    if args.deploy_public:
        data += record(5, "oriole/deploy-signers", 0o100400, signers(args.deploy_public, args.pairing))
    data += record(4, "oriole-entry", 0o100755, entry) + record(0, "TRAILER!!!", 0, b"")
    packed = subprocess.check_output(["lz4", "-l", "-9", "-c"], input=data)
    if subprocess.check_output(["lz4", "-dc"], input=packed) != data:
        raise ValueError("LZ4 round trip failed")
    return packed


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("entry", "early", "seed", "drivers", "pairing", "device", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--deploy-public", type=Path, help="Opt in to signed system activation with this independent public key")
    parser.add_argument("--shell", type=Path, help="Standalone boot-only shell upgrade")
    parser.add_argument("--update-nonce", type=Path)
    parser.add_argument("--uuid", type=uuid.UUID, required=True)
    parser.add_argument("--allow-slot-success", action="store_true", required=True)
    os.umask(0o077)
    args = parser.parse_args()
    packed = assemble(args)
    with args.output.open("xb") as out:
        out.write(packed)
