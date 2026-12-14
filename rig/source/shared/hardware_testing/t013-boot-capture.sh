#!/bin/sh
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
old="$share/T013-rom-load-native"
dest="$share/T013-candidate-native"
mkdir "$dest"
work="$(mktemp -d)"
exec 3>&1
phase=guard
cleanup() {
  rc=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/return.log"
  for f in rom-descriptors.hex fresh-descriptors.hex acquisition.json; do
    if [ -f "$work/$f" ]; then cp "$work/$f" "$dest/$f"; fi
  done
  rm -rf "$work"
  cat "$dest/return.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$work"
exec >> "$dest/return.log" 2>&1
stop() { echo "T013 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
echo "utc_start=$(date -u +%FT%TZ)"
echo 'T020 found no qualified watcher; no extra target cycle for host event delivery.'
echo 'No post-load fresh-zero assumption; no picotool or flash command in this boot/capture invocation.'
[ -f "$old/verify-pass" ] || stop "missing successful load gate"
grep -q '^runner_exit=0 phase=verified-load-only-still-ROM ' "$old/verified-load.log" || stop "missing native successful load phase"
grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$old/runner-status.txt" || stop "load runner receipt incomplete"
sha256sum "$old/verified-load.log" "$old/picotool-load-raw.log"
cp "$share/t017-rom-guard.py" .
cp "$share/t013-app-plan.py" .
cp "$share/t007-acquire.py" collector.py
printf '%s\n' 'd09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  t017-rom-guard.py' \
              '3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg' \
              '1d3c6d7e33467390e513cccd888f71d7aa061d35a4ad418f3cc6fa02c650ef28  t013-app-plan.py' \
              '05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9  collector.py' | sha256sum -c -
before="$(ident 3-1)"; probe="$(ident 3-2)"
predev="$(cat "$old/prior-d1-address")"
romdev="$(echo "$before" | cut -d'|' -f2)"
echo "before 3-1: $before"; echo "before 3-2: $probe"
[ "$before" = "$(cat "$old/exact-post-load-rom")" ] || stop "ROM tuple does not match verified-load generation"
[ "$probe" = "$(cat "$old/exact-zero")" ] || stop "Zero tuple does not match verified-load receipt"
python3 -I -B t017-rom-guard.py "$predev" > "$dest/rom-tuple.json"
cat "$dest/rom-tuple.json"
cmp rom-descriptors.hex "$old/rom-descriptors.hex" || stop "ROM descriptor bytes differ from verified-load receipt"
cmp "$dest/rom-tuple.json" "$old/post-load-rom-tuple.json" || stop "ROM tuple differs from verified-load receipt"
echo 'ROM descriptor bytes match held verified-load generation'
[ "$before" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed before reset"
phase=single-serial-bound-reset-run
openocd -c noinit -f interface/cmsis-dap.cfg -c 'adapter serial 5044466888A8CC1C' \
   -f target/rp2040.cfg -c 'adapter speed 1000' -c 'gdb_port disabled' \
   -c 'tcl_port disabled' -c 'telnet_port disabled' -c init -c 'reset run' -c shutdown \
   > "$dest/openocd-reset-run.log" 2>&1 && rc=0 || rc=$?
echo "separate stock serial-bound OpenOCD reset run exit=$rc"
cat "$dest/openocd-reset-run.log"
[ "$rc" -eq 0 ] || stop "reset run failed; no retry"
phase=fresh-candidate-enumeration
i=0
while :; do
  d=/sys/bus/usb/devices/3-1
  if [ -r "$d/product" ] && [ -r "$d/devnum" ] && [ -r "$d/bConfigurationValue" ]; then
    newdev="$(cat "$d/devnum")"
    if [ "$newdev" != "$romdev" ] && [ "$(cat "$d/bConfigurationValue")" = 1 ]; then break; fi
  fi
  i=$((i+1)); [ "$i" -lt 100 ] || stop "no fresh configured YD app after reset run"
  sleep .1
done
after="$(ident 3-1)"
echo "after 3-1: $after"
echo "after 3-2: $(ident 3-2)"
[ "$newdev" != "$predev" ] || stop "candidate address is not a new generation"
[ "$after" = "3|$newdev|cafe:4009|5044187858B16B0C|MiniMIDI V2 Slice 1 YD v1" ] || stop "wrong fresh app"
[ "$probe" = "$(ident 3-2)" ] || stop "probe changed after reset"
lsusb -s "$(printf '003:%03d' "$newdev")" -v > "$dest/fresh-lsusb-v.txt" 2>&1
python3 -I -B t013-app-plan.py "$predev" "$dest/fresh-lsusb-v.txt"
[ "$after" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed across descriptor reads"
python3 -I -B - <<'PYREF'
from pathlib import Path
import json
p=Path("acquisition.json")
d=json.loads(p.read_text())
d["refs"]["buildLoad"]="hardware_testing/T013-rom-load-native/verified-load.log and picotool-load-raw.log"
d["refs"]["lifecycle"]="hardware_testing/T020-host-event-gap.md + capture.jsonl#lifecycle"
p.write_text(json.dumps(d)+"\n")
PYREF
phase=single-traffic-only-fixture
echo 'T013 invoke pinned native fixture once, traffic-only (T020 gap, no --control).'
python3 -I -B -u collector.py acquire acquisition.json > "$dest/capture.jsonl" 2> "$dest/capture.stderr" && arc=0 || arc=$?
echo "acquisition collector exit=$arc"
if [ -s "$dest/capture.jsonl" ]; then
  python3 -I -B - "$dest/capture.jsonl" <<'PYMON'
import json, sys
for line in open(sys.argv[1]):
    doc=json.loads(line)
    if doc["kind"] == "receipt":
        cap=doc["evidence"]["capture"]
        print("completeTransport:", doc["completeTransport"], "rows:", len(doc["evidence"]["events"]))
        print("capture errors:", cap["errors"], "selected lifecycle events:", len(cap["usbEvents"]))
        print("quiet windows:", doc["quietWindows"])
    elif doc["kind"] == "error":
        print("fixture error:", doc["error"])
PYMON
fi
echo "native receipts in $dest" >&3
exit "$arc"
