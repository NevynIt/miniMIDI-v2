#!/usr/bin/env bash
# Private operator bundle. Keep firmware, board IDs and takes off the website.
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
stop=/tmp/minimidi-watch-20261219/STOP
guard() { test ! -e "$stop" && test ! -L "$stop" || exit 1; }
guard
p=build/r143/panel
b=build/r143
work=$(mktemp -d "$b/kit-XXXXXX")
trap 'rm -rf -- "$work"' EXIT
kit="$work/R122"
dest="$kit/build/r127"
mkdir -p "$kit/r127" "$dest"/{A,C}
cp r127/{compare,pair,take}.py "$kit/r127/"
cp r127/R122.md "$kit/"
cp "$p"/{client-A,client-C,fixture,expected.json} "$dest/"
for role in A C; do
    cp "$p/$role/descriptors.bin" "$dest/$role/"
    for ext in bin uf2; do
        cp "$p/$role/r127_$role.$ext" "$dest/$role/R143-$role.$ext"
    done
    # Native executable must refuse a launch lacking the verified device arguments.
    if "$dest/client-$role" >"$work/log" 2>&1; then exit 1; fi
    grep -q "^$role hold: use take.py" "$work/log"
    if nm -Du "$dest/client-$role" | grep -E ' (socket|recv|connect|send)@'; then exit 1; fi
done
(cd "$kit" && find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS)
guard
tar --mtime=@1797811200 --owner=0 --group=0 --sort=name -czf "$work/R122.tar.gz" -C "$work" R122
mkdir "$work/verify"
tar xzf "$work/R122.tar.gz" -C "$work/verify"
(
    cd "$work/verify/R122"
    sha256sum -c SHA256SUMS
    python3 -B r127/pair.py 701 straight midi
    python3 -B r127/pair.py 702 straight midi --cut
    python3 -B r127/pair.py 703 onset both
    python3 -B r127/compare.py build/r127/takes/703 --separate-hosts
)
guard
# Never overwrite captures or a previous different kit.
if [[ -e "$b/R122" ]]; then
    cmp "$kit/SHA256SUMS" "$b/R122/SHA256SUMS"
    (cd "$b/R122" && sha256sum -c SHA256SUMS --quiet)
else
    mv "$kit" "$b/R122"
fi
mv "$work/R122.tar.gz" "$b/"
(cd "$b" && sha256sum R122.tar.gz)
