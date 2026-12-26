#!/bin/sh
# Stage only. The operator chooses which service to start.
set -eu
cd "$(dirname "$0")"
root=${DESTDIR:-}
app="$root/opt/minimidi-crossing15"
unit="$root/etc/systemd/system/minimidi-crossing15.service"
if [ -z "$root" ]; then
    arch=$(dpkg --print-architecture)
else
    case "$root" in /*) test "$root" != / ;; *) exit 2 ;; esac
    arch=${TEST_ARCH:?set TEST_ARCH with DESTDIR}
fi
test "$arch" = "$(cat ARCH)" || { echo "Wrong userspace for this archive" >&2; exit 1; }
sha256sum --quiet -c SHA256SUMS
sha256sum --quiet -c banks.sha256
case "${1:-install}" in
install)
    test ! -e "$app" && test ! -e "$unit" || { echo "Already installed, refusing overwrite" >&2; exit 1; }
    install -d -m755 "$app"
    install -m755 crossing "$app/"
    cp -R pack "$app/"
    chmod -R a+rX "$app/pack"
    install -m644 ARCH LICENSE GRIDPICO-LICENSE banks.sha256 crossing.py "$app/"
    install -Dm644 minimidi-crossing15.service "$unit"
    ;;
remove)
    if [ -z "$root" ] && systemctl is-active --quiet minimidi-crossing15.service; then
        echo "Stop minimidi-crossing15.service before removal" >&2
        exit 1
    fi
    cmp ARCH "$app/ARCH"
    cmp crossing "$app/crossing"
    cmp minimidi-crossing15.service "$unit"
    rm "$unit"
    for file in ARCH LICENSE GRIDPICO-LICENSE banks.sha256 crossing.py crossing; do rm "$app/$file"; done
    for file in pack/*.* pack/GM/*; do cmp "$file" "$app/$file"; rm "$app/$file"; done
    rmdir "$app/pack/GM" "$app/pack"
    rmdir "$app"
    ;;
*) exit 2 ;;
esac
