# Loaded by a synthetic NVMe test overlay only. No external network.
set -eu
export PATH=/run:/run/current-system/sw/bin:/bin
grep -aq linux,dummy-virt /sys/firmware/devicetree/base/compatible
trap 'journalctl -b --no-pager -u oriole-switch.service | tail -28; systemctl --failed --no-pager' EXIT
for i in $(seq 1 40); do test ! -S /run/oriole-switch.sock || break; sleep 1; done
test -S /run/oriole-switch.sock
ip link set lo up
ssh-keygen -q -t ed25519 -N '' -f /run/labssh
cat /run/labssh.pub > /home/luna/.ssh/authorized_keys
cat > /run/ssh-pixel <<'SH'
#!/bin/sh
exec ssh -F /dev/null -o UserKnownHostsFile=/run/testhosts -o StrictHostKeyChecking=accept-new -o BatchMode=yes -i /run/labssh -p 2222 luna@127.0.0.1 "$@"
SH
chmod 700 /run/ssh-pixel
/bin/dropbear -F -E -m -s -w -j -k -G luna -T 2 -I 240 -r /etc/phone.key -p 127.0.0.1:2222 &
server=$!
sleep 1
test "$(ssh-pixel 'id -u')" = 1000
export ORIOLE_SIGNING_KEY=/lab-sign
python=$(echo /nix/store/*-python3-3.*/bin/python3 | cut -d' ' -f1)
if grep -q oriole.lab=saved /proc/cmdline; then
    old=$(readlink -f /run/current-system)
    if ORIOLE_SIGNING_KEY=/run/labssh "$python" /send.py /; then exit 1; fi
    test "$(readlink -f /run/current-system)" = "$old"
    echo "Oriole lab rejected SSH login key as signer"
    "$python" /send.py /
    test "$(ssh-pixel 'cat /etc/oriole-switch-test')" = activated
    test "$(readlink -f /run/current-system)" = "$(cat /target)"
    echo "Oriole lab switched over SSH"
else
    test "$(readlink -f /run/current-system)" = "$(cat /target)"
    test "$(ssh-pixel 'cat /etc/oriole-switch-test')" = activated
    echo "Oriole lab switched generation survived reboot"
    "$python" /send.py --rollback
    test ! -e /etc/oriole-switch-test
    test "$(readlink -f /run/current-system)/init" = "$(readlink /oriole-state/system/stage-2)"
    echo "Oriole lab rolled back over SSH"
fi
kill "$server"
