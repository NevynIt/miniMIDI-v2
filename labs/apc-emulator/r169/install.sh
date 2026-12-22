#!/bin/sh
# Stage only. The operator chooses which service to start.
set -eu
cd "$(dirname "$0")"
root=${DESTDIR:-}
app="$root/opt/minimidi-crossing"
unit="$root/etc/systemd/system/minimidi-crossing.service"
if [ -z "$root" ]; then
    arch=$(dpkg --print-architecture)
else
    case "$root" in /*) test "$root" != / ;; *) exit 2 ;; esac
    arch=${TEST_ARCH:?set TEST_ARCH with DESTDIR}
fi
test "$arch" = "$(cat ARCH)" || { echo "Wrong userspace for this archive" >&2; exit 1; }
sha256sum --quiet -c SHA256SUMS
case "${1:-install}" in
install)
    test ! -e "$app" && test ! -e "$unit" || { echo "Already installed, refusing overwrite" >&2; exit 1; }
    install -d -m755 "$app"
    install -m755 crossing "$app/"
    install -m644 ARCH LICENSE GRIDPICO-LICENSE Crossing.mmp crossing.py "$app/"
    install -Dm644 minimidi-crossing.service "$unit"
    ;;
remove)
    if [ -z "$root" ] && systemctl is-active --quiet minimidi-crossing.service; then
        echo "Stop minimidi-crossing.service before removal" >&2
        exit 1
    fi
    cmp ARCH "$app/ARCH"
    cmp crossing "$app/crossing"
    cmp minimidi-crossing.service "$unit"
    rm "$unit"
    for file in ARCH LICENSE GRIDPICO-LICENSE Crossing.mmp crossing.py crossing; do rm "$app/$file"; done
    rmdir "$app"
    ;;
*) exit 2 ;;
esac
