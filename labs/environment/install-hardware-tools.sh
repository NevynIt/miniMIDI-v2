#!/usr/bin/env bash
# Install the hardware design tools in the Debian 12 Labs image as root.
set -euo pipefail

kicad_version=10.0.9
spice_version=47
kicad_file=kicad-${kicad_version}-x86_64.AppImage.tar
spice_file=ngspice-${spice_version}.tar.gz
kicad=/opt/kicad-${kicad_version}
spice=/opt/ngspice-${spice_version}
cache=${1:-}

if [[ $(dpkg --print-architecture) != amd64 ]]; then
    echo "The pinned KiCad full AppImage requires amd64." >&2
    exit 1
fi

export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y --no-install-recommends \
    libgtk-3-0 libglu1-mesa libegl1 libglx-mesa0 \
    bison flex libreadline-dev libxaw7-dev \
    gerbv freecad python3-numpy python3-scipy

work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

download() {
    local file=$1 url=$2 digest=$3 target="$work/$1"
    if [[ -n $cache && -f $cache/$file ]]; then
        cp -- "$cache/$file" "$target"
    else
        curl --fail --silent --show-error --location --retry 3 "$url" -o "$target"
    fi
    printf '%s  %s\n' "$digest" "$target" | sha256sum --check
}

if [[ ! -x $kicad/AppRun ]]; then
    download "$kicad_file" "https://kicad-downloads.s3.cern.ch/appimage/stable/$kicad_file" \
        3afa0791db860485b4baa4e914d4d0ae335771369d9cc7b234ad3957d0c5fa2b
    (
        cd "$work"
        tar --extract --file "$kicad_file"
        "./${kicad_file%.tar}" --appimage-extract >/dev/null
        test -d squashfs-root/usr/share/kicad/3dmodels
        mv -T "$(realpath squashfs-root)" "$kicad"
    )
fi

for entry in kicad kicad-cli eeschema pcbnew gerbview pcb_calculator kicad-python; do
    command=$entry
    launcher=AppRun
    case $entry in
        kicad-cli) launcher=sharun ;;
        kicad-python) launcher=sharun; command=python3.11 ;;
    esac
    printf '#!/bin/sh\nexec "%s/%s" "%s" "$@"\n' "$kicad" "$launcher" "$command" > "$work/$entry"
    install -m 755 "$work/$entry" "/usr/local/bin/$entry"
done

if [[ ! -x $spice/bin/ngspice ]]; then
    download "$spice_file" "https://downloads.sourceforge.net/project/ngspice/ng-spice-rework/$spice_version/$spice_file" \
        894e649651f1838a14095e5a5439e7d3aa63e87ede14d283173fda4fcdef675f
    tar --extract --gzip --file "$work/$spice_file" --directory "$work"
    (
        cd "$work/ngspice-$spice_version"
        ./configure --prefix="$spice" --with-x --with-readline=yes \
            --enable-xspice --enable-osdi --enable-openmp CFLAGS=-O2
        make -j "${HARDWARE_BUILD_JOBS:-6}"
        make DESTDIR="$work/staged" install
        mv -T "$work/staged$spice" "$spice"
    )
fi
ln -sfn "$spice/bin/ngspice" /usr/local/bin/ngspice

export XDG_CONFIG_HOME="$work/config" XDG_CACHE_HOME="$work/cache"
kicad-cli version
kicad-python -c 'import pcbnew; print("pcbnew", pcbnew.GetBuildVersion())'
ngspice --version
