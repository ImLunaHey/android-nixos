#!/bin/sh
# Linux host only. Exercise the board guard without invoking init or drivers.
set -eu
src=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

"${CC:-cc}" -Wall -Wextra -Werror -I"$src" -x c -o "$work/check" - <<'EOF'
#define main probe_main
#include "usb.c"
#undef main
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "bound")) return bound(argv[2]) ? 0 : 1;
    bool restart = argc == 2 && !strcmp(argv[1], "restart-only");
    return oriole_board() && (restart || usb_board()) ? 0 : 1;
}
EOF
"${CC:-cc}" -Wall -Wextra -Werror -DORIOLE_BOOTLOADER_MARKER "$src/check-marker.c" -o "$work/marker"
"$work/marker" 2>"$work/marker-log" || { cat "$work/marker-log" >&2; exit 1; }
"${CC:-cc}" -Wall -Wextra -Werror "$src/check-marker.c" -o "$work/restart"
"$work/restart" 2>"$work/restart-log" || { cat "$work/restart-log" >&2; exit 1; }
"${CC:-cc}" -Wall -Wextra -Werror -DCHECK_USB "$src/check-marker.c" -o "$work/usb-test"
"$work/usb-test" 2>"$work/usb-log" || { cat "$work/usb-log" >&2; exit 1; }

if [ "$#" -eq 1 ]; then
    # Use the exact binary property values from an already overlaid DTB.
    python3 - "$1" "$work" <<'PY'
import pathlib, subprocess, sys
for node, key in [("/", "compatible"), ("/google_bms", "google,bee-name"),
                  ("/pixel-reboot", "compatible"),
                  ("/system-controller@17460000", "compatible"),
                  ("/usb@11110000/dwc3", "compatible"),
                  ("/usb@11110000/dwc3", "dr_mode")]:
    values = subprocess.check_output(["fdtget", "-t", "bu", sys.argv[1], node, key])
    path = pathlib.Path(sys.argv[2]) / node.lstrip("/") / key
    path.parent.mkdir(exist_ok=True, parents=True)
    path.write_bytes(bytes(map(int, values.split())))
keys = subprocess.check_output(["fdtget", "-p", sys.argv[1], "/google_bms"]).split()
if b"google,gbms-providers" in keys:
    raise SystemExit("Extra GBMS references need review")
PY
    (cd "$work" && ./check)
    "$work/marker" "$work"
fi

cd "$work"
mkdir -p google_bms
printf '5-00500\000' > google_bms/google,bee-name
./marker .
touch google_bms/google,gbms-providers
if ./marker . 2>failure; then exit 1; else test "$?" -eq 1; fi
rm google_bms/google,gbms-providers
printf 'other\000' > google_bms/google,bee-name
if ./marker . 2>failure; then exit 1; else test "$?" -eq 1; fi
usb=usb@11110000/dwc3
mkdir -p "$usb" pixel-reboot system-controller@17460000
printf 'google,pixel-reboot\000' > pixel-reboot/compatible
printf 'samsung,gs101-pmu\000syscon\000' > system-controller@17460000/compatible
printf 'synopsys,dwc3\000' > "$usb/compatible"
printf 'peripheral\000' > "$usb/dr_mode"
printf 'google,GS101 Oriole\000google,GS101\000' > compatible
./check
reject() {
    if ./check "$@" 2>failure; then
        echo "Unexpected hardware match" >&2
        exit 1
    else
        test "$?" -eq 1
    fi
}
for other in 'google,gs101' 'google,GS101' 'google,GS101 Oriole-extra' 'google,GS101 Raven'; do
    printf '%s\000' "$other" > compatible
    reject
done
printf 'google,GS101 Oriole' > compatible
reject
printf 'google,GS101 Oriole\000' > compatible
printf 'host\000' > "$usb/dr_mode"
reject
rm "$usb/dr_mode"
reject
./check restart-only
printf 'peripheral\000' > "$usb/dr_mode"
printf 'google,other-reboot\000' > pixel-reboot/compatible
reject
printf 'google,pixel-reboot\000' > pixel-reboot/compatible
rm system-controller@17460000/compatible
reject
reject restart-only
mkdir device
ln -s device binding
./check bound binding
rmdir device
reject bound binding
grep -q 'binding (errno=110)' failure
echo 'Board and driver binding checks passed'
