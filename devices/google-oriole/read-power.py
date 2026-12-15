"""Read the installed Pixel's battery samples via the paired Mac shortcut."""
from dataclasses import dataclass
import re
import subprocess
import sys


# Filter locally on the phone. Never copy an unfiltered kernel log to the Mac.
QUERY = ("cat /proc/uptime; /bin/busybox dmesg | "
         "grep 'oriole ui: battery soc256=' | tail -120")
ROW = re.compile(
    r"\[\s*(\d+\.\d+)\]\s*(?:\[\s*T\d+\]\s*)?oriole ui: battery "
    r"soc256=(\d+) mV=(\d+) dC=(-?\d+) mA=(-?\d+) avg=(-?\d+) "
    r"qh=(-?\d+) wired=([01]) phase=(\d+) charging=([01])"
)


@dataclass(frozen=True)
class Sample:
    time: float
    soc: int
    mv: int
    decic: int
    ma: int
    avg: int
    qh: int
    wired: int
    phase: int
    charging: int

    def inflow(self):
        return (self.wired and self.charging and self.phase <= 3 and
                self.ma >= 20 and self.avg >= 20 and 50 <= self.decic < 400)


def parse(output):
    lines = output.splitlines()
    if not lines or not re.fullmatch(r"\d+\.\d+ \d+\.\d+", lines[0]):
        raise ValueError("Missing phone uptime")
    now = float(lines[0].split()[0])
    samples = []
    for line in lines[1:]:
        match = ROW.fullmatch(line)
        if not match:
            raise ValueError("Unexpected sample format")
        row = Sample(float(match[1]), *map(int, match.groups()[1:]))
        if (not 0 <= row.soc <= 25600 or not -32768 <= row.qh <= 32767
                or not 2500 <= row.mv <= 4600 or row.phase > 15
                or (samples and row.time <= samples[-1].time)):
            raise ValueError("Invalid or unordered sample")
        samples.append(row)
    if not samples or not -1 <= now - samples[-1].time <= 75:
        raise ValueError("No recent battery sample")
    return samples


def gain(samples):
    # Three distinct minute readings, two increases in the signed 16-bit
    # accumulator. Do not infer uninterrupted current between log entries.
    rows = samples[-3:]
    if len(rows) != 3 or not all(row.inflow() for row in rows):
        return False
    # Live logging emits one entry per 60 samples. Reject changes greater
    # than 60 times the on-device per-sample limit.
    return all(55 <= b.time - a.time <= 75 and 0 < (b.qh - a.qh) % 65536 <= 240
               for a, b in zip(rows, rows[1:]))


def main():
    output = subprocess.check_output(["ssh-pixel", QUERY], timeout=16, text=True)
    samples = parse(output)
    print("uptime_s    SOC     mV    degC    mA    avg_mA     QH   wired  phase  charging")
    for r in samples:
        print(f"{r.time:8.1f} {r.soc/256:6.2f}% {r.mv:5} {r.decic/10:6.1f} "
              f"{r.ma:+6} {r.avg:+8} {r.qh:7} {r.wired:6} {r.phase:6} {r.charging:8}")
    last = samples[-1]
    if last.phase in (6, 7) or last.phase >= 10 or not 50 <= last.decic < 400:
        sys.exit("Stop the test. Check charger status and temperature on the Pixel.")
    print("Battery gain observed over two intervals" if gain(samples)
          else "No sustained gain verified in the latest three samples")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        sys.exit(f"Power check unavailable — {exc}")
