"""Check an isolated QEMU console log from the packed Oriole stage-2 image."""
import argparse
from pathlib import Path

STEPS = (
    "Machine model: linux,dummy-virt",
    "oriole ui: launching NixOS stage 2",
    "oriole: registered Nix store",
    "oriole ui: NixOS stage 2 service running under systemd",
    "QEMU display pattern checked in memory",
    "QEMU checked touch files only",
    "QEMU checked Wi-Fi files only",
    "live guard armed",
    "QEMU s2idle and alarm resume passed",
    "Trusted: 0",
    "Oriole stage 2 Nix daemon and store verified",
    "Reached target Multi-User System",
    "QEMU live guard survived 50 seconds",
    "live heartbeat timed out",
    "requesting ordinary restart",
    "reboot: Restarting system",
)


TRANSFER_STEPS = (
    STEPS[0], "waiting for pinned NixOS payload", *STEPS[4:9],
    "/payload.tar.gz: OK", "pinned NixOS payload ready", STEPS[1], STEPS[2],
    *STEPS[9:12], "QEMU upload to shell transition passed", *STEPS[-3:],
)


def check(log, split=False):
    for forbidden in ("Kernel panic", "Failed to start ", "Failed to mount ",
                      "systemd-udevd[", "Oriole installed state ready", "service stopped early",
                      "live startup timeout", "QEMU guard failed", "Refusing.", "Decoding failed"):
        if forbidden in log:
            raise ValueError("Unexpected console message: " + forbidden)
    if split and ("NixOS upload rejected" in log or STEPS[12] not in log):
        raise ValueError("Incomplete staged boot")
    end = 0
    for marker in TRANSFER_STEPS if split else STEPS:
        pos = log.find(marker, end)
        if pos < 0:
            raise ValueError("Missing or out-of-order console message: " + marker)
        end = pos + len(marker)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("log", type=Path)
    cli.add_argument("--split", action="store_true")
    args = cli.parse_args()
    check(args.log.read_text(errors="replace"), args.split)
    print("QEMU stage 2, untrusted Nix client, multi-user target and guard verified")
