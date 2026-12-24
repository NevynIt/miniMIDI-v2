#!/bin/bash
# Called for each architecture from build.sh after the checks.
set -euo pipefail
name=crossing15-$arch
folder=$out/$name
mkdir -p "$folder"
cp "$src"/{crossing.py,install.sh,minimidi-crossing15.service,README.md} "$folder"
cp "$base/LICENSE" "$out/build/crossing" "$folder"
cp "$base/runtime/vendor/r157/GRIDPICO-LICENSE" "$folder"
cp -R "$base/pack" "$folder/"
(cd "$folder"; chmod -R a+rX pack; sha256sum pack/*.* pack/GM/* > banks.sha256)
echo "$arch" > "$folder/ARCH"
(
  cd "$folder"
  chmod 644 ARCH LICENSE GRIDPICO-LICENSE banks.sha256 crossing.py minimidi-crossing15.service README.md
  chmod 755 install.sh crossing
  sha256sum ARCH LICENSE GRIDPICO-LICENSE banks.sha256 crossing.py install.sh minimidi-crossing15.service crossing README.md > SHA256SUMS
  chmod 644 SHA256SUMS
)
cd "$out"
tar --sort=name --mtime=@0 --owner=0 --group=0 --mode=u+rwX,go+rX -czf "../$name.tar.gz" "$name"
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
tar -xzf "../$name.tar.gz" -C "$root"
cd "$root/$name"
export DESTDIR="$root/fake" TEST_ARCH="$arch"
mkdir -p "$DESTDIR"/{opt/minimidi,etc/systemd/system,var/lib/minimidi-crossing15}
echo original > "$DESTDIR/opt/minimidi/player.py"
echo network > "$DESTDIR/etc/systemd/system/minimidi-network.service"
echo keep > "$DESTDIR/var/lib/minimidi-crossing15/MySet.mmp"
find "$DESTDIR" -type f -print0 | sort -z | xargs -0 sha256sum > before
if TEST_ARCH=wrong ./install.sh 2>/dev/null; then exit 1; fi
./install.sh
cmp "$out/build/crossing" "$DESTDIR/opt/minimidi-crossing15/crossing"
 (cd "$DESTDIR/opt/minimidi-crossing15"; printf "status\\n" | "${qemu[@]}" ./crossing) | grep "enabled=0 slots=1 panic=0 running=0"
if ./install.sh 2>/dev/null; then exit 1; fi
./install.sh remove
sha256sum --quiet -c before
test ! -e "$DESTDIR/opt/minimidi-crossing15"
test ! -e "$DESTDIR/etc/systemd/system/minimidi-crossing15.service"
echo "Staged install, silent start, wrong ABI and overwrite refused, rollback, travel and project sentinels passed"
