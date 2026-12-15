"""Assemble the private NixOS stage-1 ramdisk on a host. No device access."""
import argparse
import base64
import hashlib
import os
from pathlib import Path
import runpy
import subprocess
import time

touch = runpy.run_path(str(Path(__file__).with_name("pack-touch.py")))

# Private, unchanged GB7N6 files from CP1A.260305.018. Google maps this
# SKU to ROW. Do not substitute a generic board file or another region.
WIFI = {
    "rfkill.ko": "13638978025f20652cdadbd36e6942d5390316bf456635d710e0aef305cbc2e7",
    "cfg80211.ko": "974a7b0e9052278f246d77325edc381bf00a528c13e4201bc33f735ccb56fa44",
    "bcmdhd4389.ko": "09ad95f9047528b8bba97845b8f44bd92317d452db95eb2d53181050a22f1a4f",
    "lib/firmware/fw_bcmdhd.bin": "8a52ffe1d71d29f3729247a31be912ff9e9b9959effa36fe94f2e3f5cccf916b",
    "lib/firmware/bcmdhd.cal_ROW": "e61a7b10d47eaa888738b1f8a41599459a68aab434d927e3be67694e88395867",
    "lib/firmware/bcmdhd_clm.blob_ROW": "e19979f8cf745617262b04f534afd75ac05225ccece2a545b6cd96236fd43466",
}


def ssh_pair(directory):
    """Package only the phone's host key and one client public key."""
    if directory.is_symlink() or not directory.is_dir() or directory.stat().st_mode & 0o077:
        raise ValueError("Use a private pairing directory")
    def read(name):
        p = directory / name
        if not p.is_file() or p.is_symlink() or p.stat().st_uid != os.getuid() or p.stat().st_size > 512:
            raise ValueError("Invalid pairing file")
        if name == "phone.key" and p.stat().st_mode & 0o077:
            raise ValueError("Insecure phone host key permissions")
        return p.read_bytes()

    algorithm = b"\0\0\0\x0bssh-ed25519"
    def public(name):
        text = read(name)
        fields = text.split()
        if len(text.splitlines()) != 1 or len(fields) < 2 or fields[0] != b"ssh-ed25519":
            raise ValueError("Expected one Ed25519 public key")
        raw = base64.b64decode(fields[1], validate=True)
        if len(raw) != 51 or not raw.startswith(algorithm+b"\0\0\0 "):
            raise ValueError("Bad Ed25519 public key")
        return raw

    client, phone = public("client.pub"), public("phone.pub")
    host = read("phone.key")
    if (client == phone or len(host) != 83 or not host.startswith(algorithm+b"\0\0\0@")
            or host[-32:] != phone[-32:]):
        raise ValueError("Check phone key and pairing")
    record = touch["record"]
    # Root owns the login directory. The shell gets a separate RAM work directory.
    return (record(20, "etc/phone.key", 0o100600, host) +
            record(21, "etc/packed-at", 0o100400, str(int(time.time())).encode()) +
            record(22, "home", 0o40755, b"") +
            record(23, "home/luna", 0o40755, b"") +
            record(24, "home/luna/.ssh", 0o40755, b"") +
            record(25, "home/luna/.ssh/authorized_keys", 0o100644,
                   b"ssh-ed25519 "+base64.b64encode(client)+b"\n"))


def pack(initrd, module, wifi_dir=None, join=False, live=False, core_check=False, deep_test=False, *, installed=False, trial=False, ack_trial=False, pairing=None):
    update = b"Installed network update ready" in initrd
    live_network = b"Live network tools ready" in initrd
    if ((pairing is not None) != (live_network or update)
            or (pairing is not None and (not live or not join or trial or core_check or deep_test
                                         or installed != update or live_network == update))
            or (update and (b"/update-nonce" not in initrd or
                            b"Oriole slot A acknowledgment enabled" not in initrd))):
        raise ValueError("Pairing requires the dedicated live network or installed update build")
    if ack_trial != (b"Oriole one-bit installed acknowledgment trial" in initrd) or (ack_trial and (
            not trial or b"Oriole automatic Fastboot RAM check" in initrd or b"/ack-nonce" not in initrd)):
        raise ValueError("Acknowledgment trial requires its own paired image")
    if trial != (b"Oriole installed boot trial" in initrd) or (trial and (
            installed or not live or core_check or deep_test or b"/dev/oriole-data" in initrd
            or b"Oriole slot A acknowledgment enabled" in initrd)):
        raise ValueError("Boot trial requires the dedicated installed trial packer")
    if installed != (b"Oriole installed state ready" in initrd) or (
            installed and (not live or core_check or deep_test)):
        raise ValueError("Installed build requires pack-installed.py")
    if not installed and b"Oriole state lab" in initrd:
        raise ValueError("The state lab is QEMU-only")
    if hashlib.sha256(module).hexdigest() != touch["FTM5"]:
        raise ValueError("Unexpected Oriole touch module")
    if not initrd.startswith(b"070701") or len(initrd) % 4 or len(initrd) > 40 * 1024**2:
        raise ValueError("Expected an uncompressed newc interface archive")
    listing = subprocess.run(["cpio", "-it"], input=initrd, check=True,
                             stdout=subprocess.PIPE).stdout.decode().splitlines()
    required = {"init", "oriole-systemd", "etc/initrd-release",
                "etc/systemd/system/oriole-ui.service"}
    network = {"bin", "bin/wpa_supplicant", "lib", "lib/firmware",
               "lib/firmware/regulatory.db", "lib/firmware/regulatory.db.p7s"}
    if live != (b"live guard armed" in initrd) or (live and not join):
        raise ValueError("Select --live --join only for the oriole-live build")
    if core_check != (b"Oriole core rehearsal" in initrd) or (core_check and not live):
        raise ValueError("Select --core-check only for oriole-core-check with --live --join")
    if deep_test != (b"Oriole firmware sleep trial" in initrd) or (deep_test and not live):
        raise ValueError("Select --deep-test only for oriole-deep-test with --live --join")
    if join:
        if wifi_dir is None or b"Wi-Fi join requested" not in initrd:
            raise ValueError("Joining requires the interactive Wi-Fi build and private drivers")
        network.add("bin/busybox")
        if pairing is not None:
            network.update({"bin/curl", "bin/dropbear", "etc/passwd", "etc/group", "etc/shells",
                            "etc/ssl/certs/ca-certificates.crt"})
            if {"etc/phone.key", "etc/packed-at"}.intersection(listing):
                raise ValueError("Unexpected private pairing material")
    elif b"Wi-Fi join requested" in initrd:
        raise ValueError("The interactive Wi-Fi build requires --join")
    if wifi_dir is not None:
        required.update(network)
    if not required.issubset(listing) or len(set(listing)) != len(listing):
        raise ValueError("Missing stage-1 paths or duplicate entries")
    for path in listing:
        if wifi_dir is not None and path in network:
            continue
        if path.split("/")[0] not in {".", "etc", "init", "nix", "oriole-systemd",
                                     "run", "tmp", "var"} or ".." in path.split("/"):
            raise ValueError("Unexpected path in initrd")
        if path.endswith((".ko", ".ftb")) or ("/firmware/" in path and not
                (wifi_dir is not None and path.startswith("nix/store/") and
                 path.endswith(("/regulatory.db", "/regulatory.db.p7s")))):
            raise ValueError("Unexpected module or firmware in public archive")
    if b"oriole ui:" not in initrd or b"ID=nixos\n" not in initrd:
        raise ValueError("Missing UI or NixOS release data")
    data = initrd + touch["record"](1, "ftm5.ko", 0o100400, module)
    if wifi_dir is not None:
        for ino, (path, digest) in enumerate(WIFI.items(), 2):
            payload = (wifi_dir / Path(path).name).read_bytes()
            if hashlib.sha256(payload).hexdigest() != digest:
                raise ValueError(f"Unexpected Wi-Fi payload {path}")
            data += touch["record"](ino, path, 0o100400, payload)
    if pairing is not None:
        data += ssh_pair(pairing)
    data += touch["record"](0, "TRAILER!!!", 0, b"")
    packed = subprocess.run(["lz4", "-l", "-9", "-c"], input=data,
                            stdout=subprocess.PIPE, check=True).stdout
    if subprocess.run(["lz4", "-dc"], input=packed,
                      stdout=subprocess.PIPE, check=True).stdout != data:
        raise ValueError("LZ4 round trip failed")
    return packed


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("initrd", type=Path)
    cli.add_argument("module", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("--wifi-dir", type=Path, help="private GB7N6 files for oriole-wifi only")
    cli.add_argument("--join", action="store_true", help="allow interactive WPA2 and DHCP")
    cli.add_argument("--live", action="store_true", help="allow the guarded session without a fixed end")
    cli.add_argument("--pairing", type=Path, help="private live SSH pairing directory")
    variant = cli.add_mutually_exclusive_group()
    variant.add_argument("--core-check", action="store_true", help="automatic timed PM core rehearsal only")
    variant.add_argument("--deep-test", action="store_true", help="automatic firmware sleep trial")
    args = cli.parse_args()
    result = pack(args.initrd.read_bytes(), args.module.read_bytes(), args.wifi_dir, args.join, args.live,
                  args.core_check, args.deep_test, pairing=args.pairing)
    if args.pairing:
        os.umask(0o077)
    with args.output.open("xb") as out:
        out.write(result)
    print(hashlib.sha256(result).hexdigest(), len(result))
