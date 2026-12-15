"""Private RAM-only Oriole stage-2 archive assembly. Never contact a phone."""
import argparse
import hashlib
from pathlib import Path
import runpy

interface = runpy.run_path(str(Path(__file__).with_name("pack-interface.py")))
record = interface["touch"]["record"]


def private_archive(drivers, pairing, *, include_etc=True):
    data = bytearray()
    files = {"ftm5.ko": interface["touch"]["FTM5"], **interface["WIFI"]}
    for ino, (name, digest) in enumerate(files.items(), 1):
        payload = (drivers / Path(name).name).read_bytes()
        if hashlib.sha256(payload).hexdigest() != digest:
            raise ValueError("Unexpected driver or firmware: " + name)
        data.extend(record(ino, name, 0o100400, payload))
    if include_etc:
        data.extend(record(19, "etc", 0o40755, b""))
    data.extend(interface["ssh_pair"](pairing))
    data.extend(record(0, "TRAILER!!!", 0, b""))
    return data


def archive_entries(data, *, separate_store):
    """Read both newc streams, including entries after the first trailer."""
    pos = trailers = 0
    entries = {}
    while pos < len(data):
        if data[pos] == 0:
            pos += 1
            continue
        if pos % 4 or data[pos:pos+6] != b"070701":
            raise ValueError("Expected aligned newc archive")
        fields = [int(data[i:i+8], 16) for i in range(pos+6, pos+110, 8)]
        mode, length, size = fields[1], fields[6], fields[11]
        pos += 110
        name = data[pos:pos+size-1].decode()
        if not 1 < size <= 4096 or data[pos+size-1] or "\0" in name:
            raise ValueError("Invalid name")
        pos = (pos + size + 3) & ~3
        end = pos + length
        if end > len(data):
            raise ValueError("Truncated payload")
        if name == "TRAILER!!!":
            trailers += 1
        else:
            if (name in entries or name != "." and any(part in ("", "..", ".") for part in name.split("/"))
                    or fields[2:4] != [0, 0] or mode >> 12 not in (4, 8, 10)
                    or mode & 0o6000 or name.endswith((".ko", ".ftb"))
                    or (separate_store and bool(trailers) != name.startswith("nix/store/"))):
                raise ValueError("Unsafe archive entry " + name)
            entries[name] = (mode, pos, end)
        pos = (end + 3) & ~3
    return entries, trailers


def validate(data, payload=None):
    entries, trailers = archive_entries(data, separate_store=payload is None)
    layout = {".", "bin", "bin/busybox", "bin/curl", "bin/dropbear", "bin/wpa_supplicant",
              "init", "lib", "lib/firmware", "lib/firmware/regulatory.db",
              "lib/firmware/regulatory.db.p7s", "nix", "nix/store", "registration", "run",
              "stage-2", "tmp", "var", "var/empty", "var/run"}
    if payload is not None:
        layout.difference_update({"registration", "stage-2"})
        layout.update({"etc", "etc/passwd", "etc/group", "etc/shells", "etc/ssl", "etc/ssl/certs",
                       "etc/ssl/certs/ca-certificates.crt", "receive"})
    if trailers != (2 if payload is None else 1) or {n for n in entries if not n.startswith("nix/store/")} != layout:
        raise ValueError("Expected public Oriole stage 2 archive")

    def content(name, kind):
        mode, start, stop = entries[name]
        if mode >> 12 != kind:
            raise ValueError("Wrong entry type for " + name)
        return data[start:stop]

    for name in layout:
        if name in ("stage-2", "init") or name.startswith(("bin/", "lib/firmware/")):
            link = content(name, 10).decode()
            if not link.startswith("/nix/store/") or link[1:] not in entries:
                raise ValueError("Missing store path for " + name)
    ui = content(content("init", 10).decode()[1:], 8)
    if payload is None:
        stage = content("stage-2", 10).decode()
        if (not stage.endswith("/init") or b"NixOS Stage 2" not in content(stage[1:], 8)
                or stage[:-5].encode() not in content("registration", 8)):
            raise ValueError("Missing stage 2 system")
        identity = stage[:-5]
    else:
        with payload.open("rb") as f:
            identity = hashlib.file_digest(f, "sha256").hexdigest()
        receiver = content(content("receive", 10).decode()[1:], 8)
        template = Path(__file__).with_name("receive.sh").read_text()
        if receiver != template.replace("@digest@", identity).replace(
                "@limit@", str(payload.stat().st_size + 1)).encode():
            raise ValueError("Payload does not match the pinned receiver")
    marker = b"NixOS stage 2 service running" if payload is None else b"waiting for pinned NixOS payload"
    if (not ui.startswith(b"\x7fELF\x02\x01") or ui[18:20] != b"\xb7\0"
            or not all(x in ui for x in (marker, b"live guard armed",
                                         b"Live network tools ready", b"Wi-Fi join requested"))
            or any(x in ui for x in (b"Oriole installed", b"bootonce-bootloader", b"/dev/oriole-data",
                                     b"Oriole slot A acknowledgment", b"Oriole state lab"))):
        raise ValueError("Expected the RAM-only stage 2 UI and registered NixOS system")
    return identity


if __name__ == "__main__":
    import mmap
    import os
    import subprocess
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("initrd", "drivers", "pairing", "output"):
        cli.add_argument(name, type=Path)
    cli.add_argument("--payload", type=Path)
    args = cli.parse_args()
    os.umask(0o077)
    with args.initrd.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as raw:
        print(validate(raw, args.payload))
        tail = private_archive(args.drivers, args.pairing)
        with args.output.open("xb") as output:
            with subprocess.Popen(["lz4", "-l", "-9", "-c"], stdin=subprocess.PIPE, stdout=output) as proc:
                proc.stdin.write(raw)
                proc.stdin.write(tail)
                proc.stdin.close()
                if proc.wait():
                    raise ValueError("LZ4 compression failed")
        digest = hashlib.sha256(raw)
        digest.update(tail)
        with subprocess.Popen(["lz4", "-dc", str(args.output)], stdout=subprocess.PIPE) as proc:
            if hashlib.file_digest(proc.stdout, "sha256").digest() != digest.digest() or proc.wait():
                raise ValueError("LZ4 round trip failed")
