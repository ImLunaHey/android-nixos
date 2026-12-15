"""Offline check of the Pixel 6 CP1A.260305.018 64 MiB RAM boot format."""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

SIZE = 67108864
KERNEL = "8c941d4cd5f529746ce013e4ff9dbb21fd3f12f0c260848fcaa2ce30068c6562"
SALT = "7925edd14ff9521304354b7f5776f440818564d1fb209662402cbac851badd81"


def verify(image, ramdisk_sha256, avbtool):
    if image.is_symlink() or not image.is_file() or image.stat().st_size != SIZE:
        raise ValueError("expected a 64 MiB RAM image including the AVB footer")
    data = image.read_bytes()
    if len(data) != SIZE or data[-64:-60] != b"AVBf":
        raise ValueError("missing AVB footer")
    if (data[:8] != b"ANDROID!" or struct.unpack_from("<I", data, 40)[0] != 4
            or data[44:1580].rstrip(b"\0") != b"rdinit=/init" or any(data[1580:4096])):
        raise ValueError("expected an unsigned v4 RAM boot with rdinit=/init")
    kernel, ramdisk = struct.unpack_from("<II", data, 8)
    if kernel != 16577818 or hashlib.sha256(data[4096:4096+kernel]).hexdigest() != KERNEL:
        raise ValueError("unexpected kernel")
    offset = (4096 + kernel + 4095) & ~4095
    if not 0 < ramdisk <= SIZE - offset - 65536:
        raise ValueError("unexpected ramdisk length")
    if hashlib.sha256(data[offset:offset+ramdisk]).hexdigest() != ramdisk_sha256:
        raise ValueError("ramdisk differs from tested payload")
    # Rebuild the footer on a private copy. Compare even the padding and
    # rollback metadata. The unsigned footer conveys no signing authority.
    extent = (offset + ramdisk + 4095) & ~4095
    with tempfile.TemporaryDirectory() as directory:
        copy = Path(directory) / "expected.img"
        copy.write_bytes(data[:extent])
        subprocess.run([sys.executable, "-B", str(avbtool), "add_hash_footer",
                        "--partition_size", str(SIZE), "--partition_name", "boot",
                        "--image", str(copy), "--hash_algorithm", "sha256",
                        "--rollback_index", "1772668800", "--salt", SALT], check=True)
        if copy.read_bytes() != data:
            raise ValueError("image differs from expected AVB packaging")
    return hashlib.sha256(data).hexdigest()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("ramdisk_sha256", help="pinned digest of the QEMU-tested generic ramdisk")
    parser.add_argument("avbtool", type=Path, help="trusted avbtool.py used for packaging")
    args = parser.parse_args()
    print(verify(args.image, args.ramdisk_sha256, args.avbtool))
