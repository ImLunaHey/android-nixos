"""Bind a private trial or boot-only update to its running initrd. Offline files only."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess


def seal(image, nonce, initial=None, *, shell=False):
    if (len(image) != 67108864 or image[:8] != b"ANDROID!" or image[-64:-60] != b"AVBf"
            or image[40:44] != b"\x04\0\0\0" or image[44:1580].rstrip(b"\0") != b"rdinit=/oriole-entry"
            or not re.fullmatch(rb"[a-f0-9]{64}\n", nonce)):
        raise ValueError("Expected the private 64 MiB v4 image and its nonce")
    kernel, length = struct.unpack_from("<II", image, 8)
    start = (4096 + kernel + 4095) & ~4095
    original, vbmeta, size = struct.unpack_from(">QQQ", image, len(image)-52)
    if (kernel != 16577818 or not 0 < length <= 32 * 1024**2
            or not start + length <= original <= vbmeta or size < 256
            or image[vbmeta:vbmeta+4] != b"AVB0" or vbmeta + size > len(image)-4096
            or any(image[-4096:-64])):
        raise ValueError("Invalid trial layout or occupied footer padding")
    raw = subprocess.run(["lz4", "-dc"], input=image[start:start+length],
                         stdout=subprocess.PIPE, check=True).stdout
    if raw.count(nonce) != 1 or b"Oriole automatic Fastboot RAM check" in raw:
        raise ValueError("Unexpected payload or nonce")
    key = nonce[:-1]
    if initial is None:
        if (shell or b"Oriole one-bit installed acknowledgment trial" not in raw or
                b"oriole/ack-nonce\0" not in raw or b"/dev/oriole-data" in raw or
                b"Installed network update ready" in raw):
            raise ValueError("Unexpected trial payload or nonce")
    else:
        kind = (b"Permanent Oriole network ready", b"oriole/deploy-signers\0",
                b"oriole/local-start\0", b"/run/current-system/etc/oriole/layout", b"pin-v1") if shell else (
                    b"Installed network update ready",)
        required = kind + (b"Oriole slot A acknowledgment enabled",
                    b"oriole/update-nonce\0", b"oriole/state-uuid\0", b"/dev/oriole-data",
                    b"oriole/etc/phone.key\0", b"oriole/home/luna/.ssh/authorized_keys\0")
        if (not re.fullmatch(rb"[a-f0-9]{64}", initial) or not all(s in raw for s in required)
                or b"oriole/ack-nonce\0" in raw or b"Oriole installed boot trial" in raw):
            raise ValueError("Unexpected network update or base image digest")
        key = hashlib.sha256(initial + key).hexdigest().encode("ascii")
    digest = hashlib.sha256(key)
    digest.update(image)
    return image[:-128] + digest.hexdigest().encode("ascii") + image[-64:]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("image", "nonce", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--initial-sha256", help="Original boot digest for boot-only updates")
    parser.add_argument("--shell", action="store_true", help="Expect a permanent shell update")
    args = parser.parse_args()
    os.umask(0o077)
    if any(p.is_symlink() or not p.is_file() for p in (args.image, args.nonce)):
        parser.error("Expected regular input files")
    result = seal(args.image.read_bytes(), args.nonce.read_bytes(),
                  None if args.initial_sha256 is None else args.initial_sha256.encode("ascii"), shell=args.shell)
    with args.output.open("xb") as out:
        out.write(result)
    print(hashlib.sha256(result).hexdigest(), len(result))
