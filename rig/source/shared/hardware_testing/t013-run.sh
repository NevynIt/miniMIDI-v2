#!/bin/sh
# One T013 attempt only. All native receipts written in the task's share folder.
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
dest="$share/T013-native"
mkdir "$dest"                     # Existing attempted receipt is a stop, never overwritten.
scratch=$(mktemp -d)
watchpid=
exec 3>&1
result=preflight
cleanup() {
  rc=$?
  trap - EXIT
  if [ -n "$watchpid" ]; then wait "$watchpid" || :; fi
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$result" "$(date -u +%FT%TZ)" >> "$dest/verified-load.log"
  for f in flash-geometry.txt fresh-descriptors.hex acquisition.json; do
    if [ -f "$scratch/$f" ]; then cp "$scratch/$f" "$dest/$f"; fi
  done
  if [ -f "$scratch/readback.bin" ]; then base64 "$scratch/readback.bin" > "$dest/readback.bin.b64"; fi
  rm -rf "$scratch"
  tail -n 40 "$dest/verified-load.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$scratch"
out="$dest/verified-load.log"
# Descriptive errors and phase markers go into retained log, not a pipe.
exec >> "$out" 2>&1
stop() { echo "T013 STOP: $*"; exit 1; }
ident() {
  dir="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$dir/busnum")" "$(cat "$dir/devnum")" \
      "$(cat "$dir/idVendor")" "$(cat "$dir/idProduct")" "$(cat "$dir/serial")" "$(cat "$dir/product")"
}
ocd() {
  openocd -c noinit -f interface/cmsis-dap.cfg -c 'adapter serial 5044466888A8CC1C' \
    -f target/rp2040.cfg -c 'adapter speed 1000' -c 'gdb_port disabled' \
    -c 'tcl_port disabled' -c 'telnet_port disabled' "$@"
}
printf 'utc_start=%s\n' "$(date -u +%FT%TZ)"
openocd --version
base64 -d "$TINYRIG_SHARED/builder/T012-46918e5fe45c.uf2.b64" > candidate.uf2
python3 -B "$share/t013-prep.py" candidate.uf2 candidate-padded.bin
cp "$share/t007-acquire.py" collector.py
cp "$share/t013-direct-swd.tcl" .
cp "$share/t013-app-plan.py" .
cat > input.sha256 <<'HASH'
0924ab614f7d2a4096c00e3a288226aeb9aa8919eee1ed9bc1c1ed37e13c5c8b  candidate.uf2
828384816ea5098a660a4c895ba2c9d9a50e6e7f046cdd2a2fdfdef742d9cf13  candidate-padded.bin
05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9  collector.py
HASH
sha256sum -c input.sha256
sha256sum candidate.uf2 candidate-padded.bin collector.py "$share/t013-prep.py" "$share/t013-run.sh" t013-direct-swd.tcl t013-app-plan.py
before="$(ident 3-1)"; probe="$(ident 3-2)"
echo "before 3-1: $before"; echo "before 3-2: $probe"
case "$before" in
  3\|[0-9]*\|cafe:4009\|5044187858B16B0C\|'miniMIDI two-run diagnostic d1-yd4m-t074-v1') ;;
  *) stop "wrong incumbent YD identity" ;;
esac
case "$probe" in
  3\|[0-9]*\|2e8a:000c\|5044466888A8CC1C\|'Debugprobe on Pico (CMSIS-DAP)') ;;
  *) stop "wrong Zero probe identity" ;;
esac
before_address="$(cat /sys/bus/usb/devices/3-1/devnum)"
python3 -u collector.py watch --seconds 42 > "$dest/load-events.jsonl" 2> "$dest/watch.stderr" &
watchpid=$!
i=0
while ! grep -q '"kind":"watch-ready"' "$dest/load-events.jsonl"; do
  kill -0 "$watchpid" 2>/dev/null || stop "event watcher exited before ready"
  i=$((i+1)); [ "$i" -lt 50 ] || stop "event watcher did not start"
  sleep .1
done
head -n 1 "$dest/load-events.jsonl"
[ "$before" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "pre-write generation changed"
result=reset-halt-probe-write-verify
echo 'T013 start single guarded OpenOCD program phase (TCL guard before erase)'
ocd -f ./t013-direct-swd.tcl -c t013_program > "$dest/openocd-program.log" 2>&1 && wrc=0 || wrc=$?
echo "OpenOCD program exit=$wrc"
cat "$dest/openocd-program.log"
[ "$wrc" -eq 0 ] || stop "OpenOCD program phase failed; no reboot or retry"
grep -q 'T013_WRITE_VERIFY_DUMP_DONE' "$dest/openocd-program.log" || stop "missing verified-dump marker"
grep -q 'T013_GUARDS_PASS bank0 4MiB 1024x4KiB; erase sectors 0..6 only' "$dest/openocd-program.log" || stop "missing geometry guard marker"
[ "$(wc -c < readback.bin)" -eq 26368 ] || stop "wrong readback size"
cmp candidate-padded.bin readback.bin
echo 'host cmp exact: all 0x6700 bytes'
printf '%s\n' '828384816ea5098a660a4c895ba2c9d9a50e6e7f046cdd2a2fdfdef742d9cf13  readback.bin' | sha256sum -c -
sha256sum readback.bin
[ "$probe" = "$(ident 3-2)" ] || stop "probe changed after readback"
if [ -e /sys/bus/usb/devices/3-1/idVendor ]; then
  [ "$before" = "$(ident 3-1)" ] || stop "unexpected USB identity on YD port before scheduled reboot"
fi
result=separate-reset-run
echo 'T013 start separate guarded reset run (no write)'
ocd -c init -c 'reset run' -c shutdown > "$dest/openocd-reboot.log" 2>&1 && rrc=0 || rrc=$?
echo "OpenOCD reboot exit=$rrc"
cat "$dest/openocd-reboot.log"
[ "$rrc" -eq 0 ] || stop "separate reset run failed, no retry"
result=app-identity
i=0
while :; do
  root=/sys/bus/usb/devices/3-1
  if [ -r "$root/product" ] && [ -r "$root/bConfigurationValue" ] && [ -r "$root/devnum" ]; then
    new_address="$(cat "$root/devnum")"
    if [ "$new_address" != "$before_address" ] && [ "$(cat "$root/bConfigurationValue")" = 1 ]; then break; fi
  fi
  i=$((i+1)); [ "$i" -lt 120 ] || stop "fresh configured YD app did not appear"
  sleep .1
done
after="$(ident 3-1)"
echo "after 3-1: $after"
echo "after 3-2: $(ident 3-2)"
[ "$probe" = "$(ident 3-2)" ] || stop "probe changed across reboot"
[ "$after" = "3|$new_address|cafe:4009|5044187858B16B0C|MiniMIDI V2 Slice 1 YD v1" ] || stop "wrong fresh app identity"
lsusb -s "$(printf '003:%03d' "$new_address")" -v > "$dest/fresh-lsusb-v.txt" 2>&1
python3 -B t013-app-plan.py "$before_address" "$dest/fresh-lsusb-v.txt"
# Watcher's bounded window stays alive through normal load and fresh app checks.
wait "$watchpid" && mrc=0 || mrc=$?
watchpid=
echo "load event watcher exit=$mrc"
result=acquisition
echo 'T013 invoke pinned native fixture once (no retry)'
if grep -q '"kind":"watch"' "$dest/load-events.jsonl"; then
  python3 -u collector.py acquire acquisition.json --control "$dest/load-events.jsonl" > "$dest/capture.jsonl" 2> "$dest/capture.stderr" && arc=0 || arc=$?
else
  echo 'Missing watcher final receipt; proceed with traffic-only fixture and explicit lifecycle gap.'
  python3 -u collector.py acquire acquisition.json > "$dest/capture.jsonl" 2> "$dest/capture.stderr" && arc=0 || arc=$?
fi
echo "acquisition collector exit=$arc"
if [ -s "$dest/capture.jsonl" ]; then
  python3 - "$dest/capture.jsonl" <<'PYMON'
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
