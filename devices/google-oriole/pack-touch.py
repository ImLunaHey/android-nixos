"""Build the private generic ramdisk only. Never contact a phone."""
import argparse
import hashlib
from pathlib import Path
import subprocess

FTM5 = "c3e457b920e48e9cc231c25020b496ff49aa41d3916b23163a7e691f6652be8c"


def record(ino, name, mode, data):
    name = name.encode("ascii") + b"\0"
    fields = (ino, mode, 0, 0, 1, 1, len(data), 0, 0, 0, 0, len(name), 0)
    header = b"070701" + b"".join(b"%08x" % x for x in fields) + name
    return header + bytes(-len(header) % 4) + data + bytes(-len(data) % 4)


def package(loose, module):
    if hashlib.sha256(module).hexdigest() != FTM5:
        raise ValueError("Expected CP1A.260305.018 Oriole ftm5.ko")
    raw = subprocess.run(["lz4", "-dc"], input=loose, stdout=subprocess.PIPE, check=True).stdout
    if raw[:6] != b"070701" or raw[110:115] != b"init\0" or int(raw[94:102], 16) != 5:
        raise ValueError("Expected a newc ramdisk starting with init")
    length = int(raw[54:62], 16)
    init = raw[116:116 + length]
    if (len(init) != length or init[:6] != b"\x7fELF\x02\x01" or
            init[18:20] != b"\xb7\x00" or b"oriole touch:" not in init):
        raise ValueError("Expected the AArch64 touch diagnostic")
    # Rebuild from a fixed allowlist. Do not copy any other input entries.
    archive = (record(1, "init", 0o100755, init) +
               record(2, "ftm5.ko", 0o100400, module) +
               record(0, "TRAILER!!!", 0, b""))
    return subprocess.run(["lz4", "-l", "-9", "-c"], input=archive,
                          stdout=subprocess.PIPE, check=True).stdout


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("loose", type=Path)
    parser.add_argument("module", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = package(args.loose.read_bytes(), args.module.read_bytes())
    with args.output.open("xb") as f:
        f.write(data)
    print(hashlib.sha256(data).hexdigest(), len(data))
