set -eu

# The script runs only inside the target system, never during the build.
test "$(tr '\000' '\n' < /proc/device-tree/compatible | head -n1)" = samsung,beyond2lte
set -- /sys/class/udc/*
test "$#" -eq 1
test -e "$1"
udc=$(basename "$1")
test "$udc" = 10c00000.usb

g=/sys/kernel/config/usb_gadget/beyond2lte-lab
test ! -e "$g"
mkdir "$g"
echo 0x1d6b > "$g/idVendor"
echo 0x0104 > "$g/idProduct"
mkdir "$g/strings/0x409"
echo android-nixos > "$g/strings/0x409/manufacturer"
echo 'SM-G975F RAM lab' > "$g/strings/0x409/product"
echo beyond2lte-lab > "$g/strings/0x409/serialnumber"
mkdir "$g/configs/c.1"
mkdir "$g/functions/acm.usb0"
ln -s "$g/functions/acm.usb0" "$g/configs/c.1/acm.usb0"
echo "$udc" > "$g/UDC"
