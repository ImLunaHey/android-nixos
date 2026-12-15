# Bootstrap only. The UI has verified the device, slot and ext4 volume.
set -eu
b=/bin/busybox
cd /oriole-state
umask 022
if [ ! -e system ]; then
    [ ! -L system ] && [ -f system.tar.xz ] && [ ! -L system.tar.xz ] || exit 1
    echo '@digest@  system.tar.xz' | $b sha256sum -c -
    $b mkdir .installing
    $b tar -xJf system.tar.xz -C .installing
    # systemd must see the same initialized ID before PID 1 starts each time.
    $b tr -d '-' < /proc/sys/kernel/random/uuid > .installing/machine-id
    $b sync
    $b mv .installing system
    $b sync
fi
[ "$($b readlink system/stage-2)" = '@system@/init' ]
[ -f system/registration ] && [ ! -L system/registration ] || exit 1
[ -f system/machine-id ] && [ ! -L system/machine-id ] || exit 1
[ "$($b wc -c < system/machine-id)" -eq 33 ]
$b grep -Eq '^[0-9a-f]{32}$' system/machine-id
$b cp system/machine-id /etc/machine-id
$b chmod 0444 /etc/machine-id
# The signed switch service publishes a generation only after activation.
# An interrupted boot keeps the original seed available on the next start.
target='@system@'
if [ -f /deploy-signers ]; then
    if [ -f system/booting ]; then
        $b rm -f system/active system/booting
        $b sync
    elif [ -f system/active ] && [ ! -L system/active ]; then
        candidate=$($b cat system/active)
        if echo "$candidate" | $b grep -Eq '^/nix/store/[a-z0-9]{32}-nixos-system-oriole-[a-zA-Z0-9.-]+$' &&
           [ "$($b wc -l < system/active)" -eq 1 ] &&
           [ -x "system$candidate/init" ] && [ -f "system$candidate/oriole-abi" ]; then
            echo "$candidate" > system/booting
            $b sync
            target=$candidate
        fi
    fi
fi
$b ln -s "$target/init" /stage-2
$b ln -s /oriole-state/system/registration /registration
$b rm /etc/passwd /etc/group /etc/shells /etc/ssl/certs/ca-certificates.crt
