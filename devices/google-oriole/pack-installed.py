"""Assemble a private, paired Oriole ramdisk. Never read a phone or flash."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import runpy
import subprocess
import uuid

interface = runpy.run_path(str(Path(__file__).with_name("pack-interface.py")))
record = interface["touch"]["record"]


def nested(raw, *, permanent=False):
    # Keep every original name and link inside /oriole. Preserve inode
    # numbers and hard links across newc records, including Nix store files.
    out = bytearray(record(1, "oriole", 0o40755, b""))
    at = 0
    seen = set()
    while at < len(raw):
        header = raw[at:at+110]
        if len(header) != 110 or not header.startswith(b"070701"):
            raise ValueError("unexpected newc header")
        size, n = int(header[54:62], 16), int(header[94:102], 16)
        at += 110
        name = raw[at:at+n]
        if not n or len(name) != n or name[-1:] != b"\0" or b"\0" in name[:-1]:
            raise ValueError("invalid newc name")
        at = (at+n+3) & ~3
        end = (at+size+3) & ~3
        if end > len(raw):
            raise ValueError("truncated archive")
        if name == b"TRAILER!!!\0":
            if size:
                raise ValueError("invalid trailer")
            # Nix and the private modules are separate cpio streams.
            while end < len(raw) and raw[end] == 0:
                end += 1
        elif name != b".\0":
            if (any(p in (b"", b".", b"..") for p in name[:-1].split(b"/"))
                    or name in seen or name in (b"device\0", b"state-uuid\0", b"ack-nonce\0", b"update-nonce\0")):
                raise ValueError("unsafe or duplicate name")
            seen.add(name)
            path = b"oriole/" + name
            out += header[:94] + b"%08x" % len(path) + header[102:] + path
            out += bytes(-len(out) % 4) + raw[at:end]
        at = end
    manager = b"local-start\0" if permanent else b"oriole-systemd\0"
    if not {b"init\0", b"lib\0", b"ftm5.ko\0", manager} <= seen:
        raise ValueError("incomplete stage 1")
    return out


def assemble(entry, stage, private, serial, volume, *, allow_slot_success=False, trial=False, return_check=False, ack_nonce=None, persistence_check=False, pairing=None, update_nonce=None):
    update = b"Installed network update ready" in stage
    if (update != (pairing is not None) or update != (update_nonce is not None)
            or (update and (not volume or not allow_slot_success or trial or return_check or
                            persistence_check or ack_nonce is not None or
                            not re.fullmatch(rb"[a-f0-9]{64}\n", update_nonce)))):
        raise ValueError("Network update requires the installed volume, pairing, nonce and opt-in slot check")
    if persistence_check != (b"Oriole RAM persistence check" in stage) or (persistence_check and (
            not volume or allow_slot_success or trial or return_check or ack_nonce is not None)):
        raise ValueError("RAM persistence check needs --persistence-check and a volume only")
    ack_trial = ack_nonce is not None
    if ack_trial != (b"Oriole one-bit installed acknowledgment trial" in stage) or (ack_trial and (
            not trial or return_check or not re.fullmatch(rb"[a-f0-9]{64}\n", ack_nonce))):
        raise ValueError("Acknowledgment trial requires --ack-trial and a fresh nonce")
    if return_check != (b"Oriole automatic Fastboot RAM check" in stage) or (return_check and not trial):
        raise ValueError("Automatic Fastboot test requires --fastboot-check only")
    if trial and (allow_slot_success or volume is not None):
        raise ValueError("Boot trial forbids the paired volume and its slot writer")
    if allow_slot_success != (b"Oriole slot A acknowledgment enabled" in stage):
        raise ValueError("slot policy mismatch between packer and installed stage")
    if not re.fullmatch(rb"[A-Za-z0-9]{8,32}", serial):
        raise ValueError("expected a private device identity")
    if (not entry.startswith(b"\x7fELF\x02\x01") or entry[18:20] != b"\xb7\x00"
            or b"/oriole/lib/modules" not in entry or b"force_normal_boot" not in entry):
        raise ValueError("expected the ARM64 recovery selector")
    image = interface["pack"](stage, (private / "ftm5.ko").read_bytes(), private,
                              join=True, live=True, installed=not trial, trial=trial, ack_trial=ack_trial,
                              pairing=pairing)
    original = subprocess.check_output(["lz4", "-dc"], input=image)
    data = nested(original)
    data += record(2, "oriole/device", 0o100400, serial)
    if ack_trial:
        data += record(3, "oriole/ack-nonce", 0o100400, ack_nonce)
    if not trial:
        data += record(3, "oriole/state-uuid", 0o100400, uuid.UUID(volume).bytes)
    if update:
        data += record(5, "oriole/update-nonce", 0o100400, update_nonce)
    data += record(4, "oriole-entry", 0o100755, entry)
    data += record(0, "TRAILER!!!", 0, b"")
    packed = subprocess.check_output(["lz4", "-l", "-9", "-c"], input=data)
    if subprocess.check_output(["lz4", "-dc"], input=packed) != data:
        raise ValueError("compression mismatch")
    return packed


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("entry", "stage", "private", "device_file", "output"):
        cli.add_argument(name, type=Path)
    target = cli.add_mutually_exclusive_group(required=True)
    target.add_argument("--uuid")
    target.add_argument("--boot-trial", action="store_true")
    target.add_argument("--fastboot-check", action="store_true")
    target.add_argument("--ack-trial", type=Path, metavar="NONCE_FILE")
    cli.add_argument("--allow-slot-success", action="store_true")
    cli.add_argument("--persistence-check", action="store_true")
    cli.add_argument("--pairing", type=Path)
    cli.add_argument("--update-nonce", type=Path)
    args = cli.parse_args()
    os.umask(0o077)
    result = assemble(args.entry.read_bytes(), args.stage.read_bytes(), args.private,
                      args.device_file.read_bytes().strip(), args.uuid,
                      allow_slot_success=args.allow_slot_success,
                      trial=args.boot_trial or args.fastboot_check or args.ack_trial is not None,
                      return_check=args.fastboot_check,
                      ack_nonce=args.ack_trial.read_bytes() if args.ack_trial else None,
                      persistence_check=args.persistence_check, pairing=args.pairing,
                      update_nonce=args.update_nonce.read_bytes() if args.update_nonce else None)
    with args.output.open("xb") as f:
        f.write(result)
    print(hashlib.sha256(result).hexdigest(), len(result))
