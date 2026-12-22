#!/usr/bin/env bash
# Host-only synthetic images from the actual ZIP members.
set -euo pipefail
ulimit -c 0
b=$(realpath "$1")
d=$b/memory
mkdir -p "$d"
cp "$b"/{ff.h,ff.c,ffunicode.c,diskio.h} "$d/"
sed 's/^#define FF_FS_READONLY 1/#define FF_FS_READONLY 0/;s/^#define FF_FS_MINIMIZE 3/#define FF_FS_MINIMIZE 0/;s/^#define FF_USE_MKFS 0/#define FF_USE_MKFS 1/' "$b/ffconf.h" > "$d/ffconf.h"
gcc -I"$d" -O2 memory.c "$d/ff.c" "$d/ffunicode.c" -o "$d/image"
cd "$d"
python3 -m zipfile -e "$b/NIGHT8-USB.zip" .
for kind in fat32 exfat; do
    ./image "$kind" > "$b/$kind.img"
done
