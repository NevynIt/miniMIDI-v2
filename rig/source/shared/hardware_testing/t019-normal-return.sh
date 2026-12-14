#!/bin/sh
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
old="$share/T019-native"
dest="$share/T019-return-native"
mkdir "$dest"
work="$(mktemp -d)"
exec 3>&1
phase=guard
cleanup() {
  rc=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/return.log"
  for f in rom-descriptors.hex d1-descriptors.hex; do
    if [ -f "$work/$f" ]; then cp "$work/$f" "$dest/$f"; fi
  done
  rm -rf "$work"
  cat "$dest/return.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$work"
exec >> "$dest/return.log" 2>&1
stop() { echo "T019 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
echo "utc_start=$(date -u +%FT%TZ)"
echo 'T020 found no qualified watcher; no extra target cycle for host event delivery.'
echo 'No reliance on current PICOBOOT CMD_STATUS; no picotool or flash command.'
cp "$share/t017-rom-guard.py" .
printf '%s\n' 'd09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  t017-rom-guard.py' \
              '3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg' | sha256sum -c -
before="$(ident 3-1)"; probe="$(ident 3-2)"
echo "before 3-1: $before"; echo "before 3-2: $probe"
[ "$before" = "3|56|2e8a:0003|E0C9125B0D9B|RP2 Boot" ] || stop "wrong currently held ROM tuple"
[ "$probe" = "3|42|2e8a:000c|5044466888A8CC1C|Debugprobe on Pico (CMSIS-DAP)" ] || stop "wrong Zero probe tuple"
python3 -B t017-rom-guard.py 55 > "$dest/rom-tuple.json"
cat "$dest/rom-tuple.json"
cmp rom-descriptors.hex "$old/rom-descriptors.hex" || stop "ROM descriptor bytes differ from T019"
echo 'ROM descriptor bytes match T019 held generation'
[ "$before" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed before reset"
phase=single-serial-bound-reset-run
openocd -c noinit -f interface/cmsis-dap.cfg -c 'adapter serial 5044466888A8CC1C' \
   -f target/rp2040.cfg -c 'adapter speed 1000' -c 'gdb_port disabled' \
   -c 'tcl_port disabled' -c 'telnet_port disabled' -c init -c 'reset run' -c shutdown \
   > "$dest/openocd-reset-run.log" 2>&1 && rc=0 || rc=$?
echo "separate stock serial-bound OpenOCD reset run exit=$rc"
cat "$dest/openocd-reset-run.log"
[ "$rc" -eq 0 ] || stop "reset run failed; no retry"
phase=fresh-D1-enumeration
i=0
while :; do
  d=/sys/bus/usb/devices/3-1
  if [ -r "$d/product" ] && [ -r "$d/devnum" ] && [ -r "$d/bConfigurationValue" ]; then
    newdev="$(cat "$d/devnum")"
    if [ "$newdev" != 56 ] && [ "$(cat "$d/bConfigurationValue")" = 1 ]; then break; fi
  fi
  i=$((i+1)); [ "$i" -lt 100 ] || stop "no fresh configured YD app after reset run"
  sleep .1
done
after="$(ident 3-1)"
echo "after 3-1: $after"
echo "after 3-2: $(ident 3-2)"
[ "$newdev" != 55 ] || stop "D1 address is not a new generation"
[ "$after" = "3|$newdev|cafe:4009|5044187858B16B0C|miniMIDI two-run diagnostic d1-yd4m-t074-v1" ] || stop "wrong fresh app"
[ "$probe" = "$(ident 3-2)" ] || stop "probe changed after reset"
lsusb -s "$(printf '003:%03d' "$newdev")" -v > "$dest/fresh-d1-lsusb-v.txt" 2>&1
od -An -v -tx1 /sys/bus/usb/devices/3-1/descriptors > d1-descriptors.hex
cmp d1-descriptors.hex "$old/pre-d1-descriptors.hex" || stop "D1 raw descriptor mismatch"
[ "$after" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed across descriptor reads"
echo 'Exact D1 config 1 and binary descriptors match T019 pre-entry; no flash-byte comparison.'
phase=fresh-D1-no-write-return-observed
echo 'T019 no-write normal return observed. Host lifecycle stream remains unqualified.'
