#!/bin/bash
set -euo pipefail
export PATH=/usr/sbin:$PATH
out=${OUT:-/mnt/data/R186}
(cd "$out"; sha256sum -c miniMIDI-Zero-IT-1.5.img.xz.sha256)
mkdir -p build/verify
cd build/verify
xz -dc "$out/miniMIDI-Zero-IT-1.5.img.xz" >extracted.img
cmp ../Zero.img extracted.img
dd if=extracted.img of=fs bs=4M skip=130 status=none
e2fsck -fn fs
mkdir root
debugfs -R 'rdump / root' fs >rdump.log 2>&1
cp --reflink=auto fs larger
truncate -s 3G larger
e2fsck -fy larger
resize2fs larger
e2fsck -fn larger
