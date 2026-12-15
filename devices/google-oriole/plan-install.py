"""Offline Oriole install review. No device access or write operations."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import uuid

BOOT = 67108864
USERDATA = 118398996480
BLOCK = 4096
LIMIT = 0xf900000
KIT = {
    "oriole-cp1a.260305.018-factory-9f6e0373.zip":
        "9f6e03733e585d43153d4e02e27588c2666bee4db4b9f33d5d67e6617b885389",
    "oriole-ota-cp1a.260305.018-cb171119.zip":
        "cb17111914619452c0a753824938b52efaa8cf7026006027838fe5ccf0aebe12",
    "platform-tools/fastboot":
        "323b6e40291dee6062145feaa85e9973f3bdf65981e86d5012ec6b299ce7d0b0",
    "platform-tools/adb":
        "4b33aa705f7c9ac99b8bf10fa145f92569ba23289cabeab5ab4b03b63ccfc1ba",
}
STOCK_BOOT = "05c2fd51bc1472a77ac524b579c7e677e604d4cf1557f9dd8dec69034c9aa0ab"
EXPECTED = {
    "product": "oriole", "version-bootloader": "slider-16.4-14548185",
    "version-baseband": "g5123b-145971-260109-B-14688209",
    "is-userspace": "no", "secure": "yes", "unlocked": "yes",
    "current-slot": "a", "slot-count": "2", "snapshot-update-status": "none",
    "slot-successful:a": "yes", "slot-unbootable:a": "no",
    "slot-successful:b": "yes", "slot-unbootable:b": "no",
    "slot-retry-count:a": "2", "slot-retry-count:b": "1",
    "max-download-size": hex(LIMIT), "logical-block-size": hex(BLOCK),
    "erase-block-size": hex(BLOCK), "partition-size:boot_a": hex(BOOT),
    "partition-size:boot_b": hex(BOOT), "partition-size:vendor_boot_a": hex(BOOT),
    "partition-size:userdata": hex(USERDATA), "partition-type:userdata": "raw",
    "partition-size:metadata": "0x1000000", "partition-size:vbmeta_a": "0x10000",
    "partition-size:dtbo_a": "0x1000000", "has-slot:boot": "yes",
    "has-slot:userdata": "no", "is-logical:boot_a": "no", "is-logical:userdata": "no",
    "battery-soc-ok": "yes",
}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def hardware(record, identity):
    require(re.fullmatch("[a-f0-9]{64}", identity) and record["serial_digest"] == identity,
            "different device")
    v = record["values"]
    for key, expected in EXPECTED.items():
        require(v.get(key) == expected, "missing or mismatched " + key)
    require(re.fullmatch(r"(?:[89][0-9]|100) %", v["battery-soc"]), "charge below 80% or unknown")
    require(re.fullmatch(r"4[0-4][0-9]{2} mV", v["battery-voltage"]), "unexpected voltage")


def digest(path, expected, size=None):
    require(path.is_file() and not path.is_symlink(), "expected regular " + path.name)
    if size is not None:
        require(path.stat().st_size == size, "wrong size " + path.name)
    with path.open("rb") as f:
        actual = hashlib.file_digest(f, "sha256").hexdigest()
    require(actual == expected, "digest mismatch " + path.name)


def boot_image(path, profile):
    digest(path, profile["boot_sha256"], BOOT)
    with path.open("rb") as f:
        h = f.read(4096)
        kernel, ramdisk = struct.unpack_from("<II", h, 8)
        require(h[:8] == b"ANDROID!" and kernel == 16577818 and
                int.from_bytes(h[40:44], "little") == 4 and
                h[44:1580].rstrip(b"\0") == b"rdinit=/oriole-entry", "unexpected boot header")
        require(hashlib.sha256(f.read(kernel)).hexdigest() ==
                "8c941d4cd5f529746ce013e4ff9dbb21fd3f12f0c260848fcaa2ce30068c6562",
                "unexpected kernel")
        offset = (4096 + kernel + 4095) & ~4095
        require(0 < ramdisk <= BOOT-offset-65536, "bad ramdisk length")
        f.seek(offset)
        require(hashlib.sha256(f.read(ramdisk)).hexdigest() == profile["ramdisk_sha256"],
                "unexpected ramdisk")
        f.seek(-64, 2)
        require(f.read(4) == b"AVBf", "missing boot footer")


def sparse(f, length, expected_uuid):
    # Only the raw and skipped runs emitted by ext2simg are accepted.
    require(28 < length <= LIMIT, "bad transfer size")
    header = struct.unpack("<I4H4I", f.read(28))
    magic, major, minor, hs, cs, block, blocks, count, crc = header
    require((magic, major, minor, hs, cs, block, blocks, crc) ==
            (0xed26ff3a, 1, 0, 28, 12, BLOCK, USERDATA // BLOCK, 0), "bad sparse geometry")
    require(0 < count <= 65536, "bad chunk count")
    used = raw = 0
    for index in range(count):
        kind, reserved, n, size = struct.unpack("<2H2I", f.read(cs))
        require(not reserved and n > 0 and used + n <= blocks, "invalid extent")
        require(kind in (0xcac1, 0xcac3), "unapproved sparse chunk")
        payload = n * block if kind == 0xcac1 else 0
        require(size == cs + payload and f.tell() + payload <= length, "bad chunk length")
        if index == 0:
            require(payload >= BLOCK, "missing first block")
            sb = f.read(BLOCK)[1024:2048]
            require(sb[56:58] == b"\x53\xef" and sb[120:136] == b"ORIOLE_STATE".ljust(16, b"\0"),
                    "unexpected ext4 signature or label")
            require(sb[104:120] == uuid.UUID(expected_uuid).bytes, "wrong filesystem UUID")
            require(int.from_bytes(sb[4:8], "little") == blocks and not any(sb[336:340])
                    and int.from_bytes(sb[24:28], "little") == 2, "bad filesystem size")
            raw = blocks - int.from_bytes(sb[12:16], "little")
            payload -= BLOCK
        if kind == 0xcac1:
            raw -= n
        f.seek(payload, 1)
        used += n
    require(f.tell() == length and used == blocks and raw == 0, "extent totals mismatch")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("profile", type=Path, help="private reference with pinned device and image hashes")
    cli.add_argument("build", type=Path)
    cli.add_argument("kit", type=Path)
    args = cli.parse_args()
    profile = json.loads(args.profile.read_text())
    record = json.loads((args.build / "hardware.json").read_text())
    hardware(record, profile["serial_digest"])
    boot_image(args.build / "candidate" / "boot.img", profile)
    state = args.build / "oriole-state" / "userdata.sparse"
    digest(state, profile["state_sha256"])
    with state.open("rb") as f:
        sparse(f, state.stat().st_size, profile["uuid"])
    digest(args.build / "stock-boot.img", STOCK_BOOT, BOOT)
    for name, expected in KIT.items():
        digest(args.kit / name, expected)
    print("Verified offline snapshot from", record["time"], "and matching stock archives, tools and boot image.")
    print("Proposed installation targets on oriole CP1A.260305.018")
    print("  boot_a      64 MiB private candidate, not approved for installation")
    print("  userdata   ", USERDATA, "bytes ext4,", state.stat().st_size, "bytes sparse")
    print("Android data would be destroyed. NixOS data would be unencrypted.")
    print("UFS startup writes the stock fips self-test block.")
    print("Confirming Return to Fastboot requests a one-time boot via 1 or 32 bytes in misc.")
    print("Only the opt-in build can also set the devinfo slot A success bit after confirmation.")
    print("BLOCKED. No live authorization or verified recovery from installed NixOS.")
    print("This program has no device or flash mode.")


if __name__ == "__main__":
    try:
        main()
    except (KeyError, TypeError, ValueError, OSError, struct.error) as e:
        raise SystemExit(f"STOP. Cannot validate plan ({e})") from e
