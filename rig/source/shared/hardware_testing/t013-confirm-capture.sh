#!/bin/sh
# T013 follow-up: read-only identity, then exactly one traffic-only capture if it passes.
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
dest="$share/T013-traffic-native"
old="$share/T013-candidate-native"
mkdir "$dest"
work="$(mktemp -d)"
exec 3>&1
phase=verify-same-candidate
cleanup() {
  rc=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/traffic.log"
  for f in acquisition.json fresh-descriptors.hex; do
    if [ -f "$work/$f" ]; then cp "$work/$f" "$dest/$f"; fi
  done
  rm -rf "$work"
  cat "$dest/traffic.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$work"
exec >> "$dest/traffic.log" 2>&1
stop() { echo "T013 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
echo "utc_start=$(date -u +%FT%TZ)"
echo 'T013 same-generation follow-up only; no reset, flash, or re-enumeration requested.'
test -f "$share/T013-rom-load-native/verify-pass"
test -f "$old/runner-status.txt"
test -f "$old/fresh-lsusb-v.txt"
test ! -s "$old/fresh-lsusb-v.txt"
test ! -e "$old/capture.jsonl"
sha256sum "$old/fresh-lsusb-v.txt" "$old/fresh-descriptors.hex"
cp "$share/t007-acquire.py" collector.py
cp "$share/t013-confirm-plan.py" .
printf '%s\n' '05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9  collector.py' 'aa499002068b55e051e7535ea98e37be778c4447ff256f4583ae4c7061861ff7  t013-confirm-plan.py' | sha256sum -c -
sha256sum "$share/t013-confirm-capture.sh" t013-confirm-plan.py
before="$(ident 3-1)"; probe="$(ident 3-2)"
echo "before 3-1: $before"; echo "before 3-2: $probe"
[ "$before" = "3|59|cafe:4009|5044187858B16B0C|MiniMIDI V2 Slice 1 YD v1" ] || stop "candidate generation/tuple is no longer exact"
[ "$probe" = "3|42|2e8a:000c|5044466888A8CC1C|Debugprobe on Pico (CMSIS-DAP)" ] || stop "Zero tuple changed"
python3 -I -B t013-confirm-plan.py 57 59 "$dest"
[ "$before" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed across current descriptor strings"
phase=first-traffic-only-fixture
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
