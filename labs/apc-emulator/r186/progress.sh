#!/bin/sh
# Fixed status fields only. Avoid writing repeatedly to flash when nothing changed.
dest=/boot/firmware/ZERO.TXT
for led in /sys/class/leds/ACT /sys/class/leds/led0; do
    if test -w "$led/trigger"; then echo heartbeat >"$led/trigger"; break; fi
done
echo 'Linux started. Waiting for player.' > "$dest"
sync "$dest"
while sleep 8; do
    state=$(python3 -I -B /opt/minimidi-crossing15/crossing.py status 2>/dev/null | cut -d'{' -f1 |grep -o 'hat=[0-9]')
    ip=no
    ip -4 addr show |grep -q 'inet 10.42.0.1/' && ip=yes
    {
        echo "Linux started. Player ${state:-waiting} (1 means splash sent and player connected)"
        echo "LCD $(cat /run/mini-lcd/stage 2>/dev/null || echo inactive)"
        echo "AP address $ip   http://10.42.0.1:8080/"
        for unit in mini-lcd minimidi-crossing15 mini-radio mini-web NetworkManager; do
            echo "$unit $(systemctl is-active "$unit.service")"
        done
        echo "Root KiB $(df -k / |awk 'NR==2{print $2}')"
        echo "Radios $(ls /sys/class/net |grep -c ^wl)"
        echo "ALSA cards $(ls -d /proc/asound/card[0-9]* 2>/dev/null|wc -l)"
    } >/run/zero-status
    if ! cmp -s /run/zero-status "$dest"; then cat /run/zero-status >"$dest"; sync "$dest"; fi
done
