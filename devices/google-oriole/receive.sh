# Executed by the RAM bootstrap with a clean environment and root-owned /.
set -eu
umask 077
b=/bin/busybox
if [ "$1" = lab ] && [ -f /lab-input ]; then
    $b cat /lab-input > /run/oriole-in &
fi
# Bound memory use even if the authenticated sender streams excess data.
$b dd bs=65536 iflag=fullblock,count_bytes count=@limit@ < /run/oriole-in > /payload.tar.gz
$b rm /run/oriole-in
echo '@digest@  /payload.tar.gz' | $b sha256sum -c -
$b mkdir /payload
umask 022
$b tar -xzf /payload.tar.gz -C /payload
$b rm /payload.tar.gz
$b rm /etc/passwd /etc/group /etc/shells /etc/ssl/certs/ca-certificates.crt
