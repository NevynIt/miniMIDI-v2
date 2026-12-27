#!/bin/bash
set -euo pipefail
src=$PWD
z=${ZERO_WORK:-/mnt/data/zero-work}
export PATH=$z/tools/usr/bin:/usr/sbin:$PATH
cd build/verify
python3 "$src/inspect_image.py" "$src"
export LD_LIBRARY_PATH=$z/cross/usr/lib/x86_64-linux-gnu
guest=$PWD/root
q=("$z/cross/usr/bin/qemu-arm" -cpu arm1176 -L "$guest")
"${q[@]}" root/usr/bin/systemctl --root="$guest" is-enabled mini-progress.service mini-radio.service mini-web.service minimidi-crossing15.service ssh.service ssh.socket NetworkManager.service rpi-resize.service |tee units
test "$(cat units)" = "$(printf 'enabled\nenabled\nenabled\nenabled\nmasked\nmasked\nenabled\nenabled')"
export PYTHONPATH=$guest/opt/minimidi-crossing15
python3 -B -c 'import radio;print(radio.profile())'|"${q[@]}" root/usr/bin/nmcli --offline connection modify connection.id miniMIDI
python3 -B -c 'import radio;print(radio.profile("offline_test_only"))'|"${q[@]}" root/usr/bin/nmcli --offline connection modify connection.id miniMIDI |grep key-mgmt
"${q[@]}" root/usr/sbin/dnsmasq --test --conf-file=/dev/null --port=0 --bind-interfaces --interface=wlan0 --dhcp-authoritative --dhcp-range=10.42.0.20,10.42.0.99,255.255.255.0,4h --dhcp-option=3 --dhcp-option=6 --dhcp-leasefile=/run/minimidi-radio/leases
cd "$PYTHONPATH"
sha256sum --quiet -c banks.sha256
cmp crossing "$src/build/app/crossing"
cmp crossing.py "$src/crossing.py"
for cpu in arm1176 max; do
    echo "Guest root and Python 3.13 on QEMU $cpu"
    q=("$z/cross/usr/bin/qemu-arm" -cpu "$cpu" -L "$guest")
    "${q[@]}" "$guest/usr/bin/python3" -u -B "$src/test.py" "${q[@]}" ./crossing
done
