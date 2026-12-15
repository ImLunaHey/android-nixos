"""Offline assertions for the Samsung RAM-root bundle; never opens a device."""
import gzip
import json
from pathlib import Path
import posixpath
import struct
import subprocess
import sys

bundle = Path(sys.argv[1])
config = dict(line.split("=", 1) for line in (bundle / "kernel.config").read_text().splitlines()
              if line.startswith("CONFIG_") and "=" in line)
required = "FHANDLE BLK_DEV_INITRD RD_GZIP EFI EFI_STUB DEVTMPFS CGROUPS NAMESPACES USER_NS INOTIFY_USER EPOLL SIGNALFD TIMERFD SECCOMP SECCOMP_FILTER UNIX PROC_FS SYSFS POSIX_TIMERS BINFMT_ELF BINFMT_SCRIPT TMPFS TMPFS_POSIX_ACL SQUASHFS SQUASHFS_ZSTD OVERLAY_FS BLK_DEV_LOOP CONFIGFS_FS USB_DWC3 USB_DWC3_EXYNOS PHY_EXYNOS5_USBDRD USB_GADGET USB_CONFIGFS USB_CONFIGFS_ACM USB_F_ACM USB_U_SERIAL".split()
for name in required:
    assert config.get("CONFIG_" + name) == "y", f"Required built-in missing: {name}"
for name in "SCSI SCSI_UFSHCD MMC ATA NVME_CORE MTD USB_STORAGE USB_UAS BLK_DEV_DM BLK_DEV_NBD BLK_DEV_RAM SWAP HIBERNATION SUSPEND WLAN WIRELESS BT NFC SOUND MEDIA_SUPPORT NVMEM_S10_CAM_EEPROM NVMEM_SYSFS EFIVAR_FS EFI_VARS_PSTORE PSTORE".split():
    assert config.get("CONFIG_" + name, "n") == "n", f"Forbidden lab feature: {name}"
assert config.get("CONFIG_EXTRA_FIRMWARE", '""') == '""', "Embedded firmware configured"

image = bundle / "Image"
with image.open("rb") as f:
    header = f.read(64)
assert header[56:60] == b"ARMd", "Not an ARM64 Linux Image"
assert struct.unpack_from("<Q", header, 16)[0] > 0, "Missing ARM64 image size"
def fdt(*args):
    return subprocess.check_output(["fdtget", str(bundle / "beyond2lte.dtb"), *args], text=True).strip()
assert fdt("/", "compatible").split()[0] == "samsung,beyond2lte"
# Locate nodes by compatible, avoiding assumptions about source label paths.
def nodes(path="/"):
    yield path
    for name in subprocess.check_output(["fdtget", "-l", str(bundle / "beyond2lte.dtb"), path], text=True).split():
        yield from nodes(path.rstrip("/") + "/" + name)
disabled = set()
blocked_nodes = {"samsung,exynos9820-ufs", "samsung,exynos7-dw-mshc-smu", "samsung,exynos9820-pcie"}
for node in nodes():
    props = subprocess.check_output(["fdtget", "-p", str(bundle / "beyond2lte.dtb"), node], text=True).split()
    if "compatible" not in props:
        continue
    compatible = fdt(node, "compatible").split()
    for value in blocked_nodes:
        if value in compatible:
            assert fdt(node, "status") == "disabled", f"Storage/radio DT node enabled: {node}"
            disabled.add(value)
assert disabled == blocked_nodes, "Missing storage/radio DT node check"
subprocess.run(["gzip", "-t", str(bundle / "initrd")], check=True)
# makeInitrdNG prepends stage 1 to the store archive. Check both concatenated
# newc archives without extracting them or holding the RAM image in memory.
initrd_entries = {}
with gzip.open(bundle / "initrd", "rb") as archive:
    while True:
        first = archive.read(1)
        while first == b"\0":
            first = archive.read(1)
        if not first:
            break
        header = first + archive.read(109)
        assert len(header) == 110 and header[:6] in (b"070701", b"070702"), "Invalid initrd CPIO header"
        size = int(header[54:62], 16)
        kind = int(header[14:22], 16) & 0o170000
        name_size = int(header[94:102], 16)
        assert 0 < name_size <= 4096, "Invalid initrd entry name"
        name = archive.read(name_size)
        assert len(name) == name_size and name.endswith(b"\0"), "Truncated initrd entry"
        name = name[:-1].decode().removeprefix("./").lstrip("/")
        archive.read(-(110 + name_size) % 4)
        assert kind != 0o120000 or size <= 4096, "Oversized initrd symlink"
        prefix = archive.read(size if kind == 0o120000 else min(size, 4))
        remaining = size - len(prefix)
        while remaining:
            chunk = archive.read(min(remaining, 1024 * 1024))
            assert chunk, "Truncated initrd payload"
            remaining -= len(chunk)
        archive.read(-size % 4)
        initrd_entries[name] = (kind, prefix)

def initrd_file(name):
    # Nix uses symlinks to store paths within the archive for these entries.
    for _ in range(32):
        assert name in initrd_entries, f"Missing initrd file: {name}"
        kind, prefix = initrd_entries[name]
        if kind != 0o120000:
            assert kind == 0o100000, f"Not a regular initrd file: {name}"
            return prefix
        target = prefix.decode()
        name = posixpath.normpath(posixpath.join(posixpath.dirname(name), target)).lstrip("/")
    raise AssertionError("Initrd symlink loop")

assert initrd_file("init") == b"\x7fELF", "Missing systemd stage 1"
assert initrd_file("nix-store.squashfs") == b"hsqs", "Missing squashfs payload"
metadata = json.loads((bundle / "source.json").read_text())
modules = bundle / "lib/modules" / metadata["moduleVersion"]
assert modules.is_dir(), "Module release mismatch"
module_files = list(modules.rglob("*.ko*"))
assert module_files, "Missing kernel modules"
for module in module_files:
    release = subprocess.check_output(["modinfo", "-F", "vermagic", str(module)], text=True).split()[0]
    assert release == metadata["moduleVersion"], f"Module version mismatch: {module.name}"
assert not list(modules.rglob("ufs*.ko*")), "UFS module in bundle"
assert not (bundle / "boot.img").exists(), "This is not an Android boot package"
report = {
    "offlineChecksPassed": True,
    "hardwareBootTested": False,
    "moduleCount": len(module_files),
    "initrdContainsStage1AndStore": True,
    "files": {name: (bundle / name).stat().st_size for name in ["Image", "initrd", "beyond2lte.dtb"]},
    "stockBootPartitionBytes": 57671680,
    "note": "File sizes do not establish Android BOOT compatibility or a valid load address.",
}
(bundle / "validation.json").write_text(json.dumps(report, indent=2) + "\n")
print(json.dumps(report, indent=2))
