"""Create an isolated loopback test fixture, never a phone image."""
import argparse
import os
from pathlib import Path
import re
import runpy
import subprocess

here = Path(__file__).parent
record = runpy.run_path(str(here / "pack-permanent.py"))["record"]
comment = "ephemeral-VM-test-only"


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--init", action="store_true", help="Generate a disposable VM-only signer")
    cli.add_argument("--host", type=Path, help="nixos-configs/phones/oriole")
    args = cli.parse_args()
    os.umask(0o077)
    key = Path("lab-sign")
    if args.init:
        if key.exists() or key.is_symlink() or key.with_suffix(".pub").exists():
            cli.error("Use a fresh private directory")
        subprocess.run(["ssh-keygen", "-q", "-t", "ed25519", "-N", "", "-f", str(key),
                        "-C", comment], check=True)
        return
    if not args.host or not key.is_file() or key.is_symlink() or key.stat().st_mode & 0o077:
        cli.error("Run --init first, then provide --host")
    pub = subprocess.check_output(["ssh-keygen", "-y", "-P", "", "-f", str(key)])
    if pub.split()[-1] != comment.encode() or pub != Path("lab-sign.pub").read_bytes():
        cli.error("Refusing to embed a non-lab key")
    target = Path("target").read_text().strip()
    if not re.fullmatch(r"/nix/store/[a-z0-9]{32}-nixos-system-oriole-[a-zA-Z0-9.-]+", target):
        cli.error("Invalid test configuration")
    files = {"switch-lab": here / "switch-lab.sh", "lab-sign": key,
             "send.py": args.host / "send.py", "bundle": Path("bundle"), "target": Path("target")}
    with Path("switch.cpio").open("xb") as out:
        for i, (name, path) in enumerate(files.items(), 500):
            out.write(record(i, "oriole/" + name, 0o100400, path.read_bytes()))
        out.write(record(0, "TRAILER!!!", 0, b""))


if __name__ == "__main__":
    main()
