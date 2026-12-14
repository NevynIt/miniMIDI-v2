#!/bin/sh
# One authorized no-flash-write ROM round trip.
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
src="$TINYRIG_SHARED/environment/T016"
dest="$share/T019-native"
mkdir "$dest"
work="$(mktemp -d)"
exec 3>&1
watchpid=
phase=preflight
cleanup() {
  rc=$?
  trap - EXIT
  if [ -n "$watchpid" ]; then wait "$watchpid" || :; fi
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/roundtrip.log"
  for f in pre-d1-descriptors.hex sram-readback.bin rom-descriptors.hex rom-args.txt post-d1-descriptors.hex; do
    if [ -f "$work/$f" ]; then
      if [ "$f" = sram-readback.bin ]; then base64 "$work/$f" > "$dest/$f.b64"
      else cp "$work/$f" "$dest/$f"; fi
    fi
  done
  rm -rf "$work"
  tail -n 55 "$dest/roundtrip.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$work"
exec >> "$dest/roundtrip.log" 2>&1
stop() { echo "T019 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
ocd() {
  mode="$1"; shift
  if [ "$mode" = core0 ]; then
    openocd -c noinit -f interface/cmsis-dap.cfg -c 'adapter serial 5044466888A8CC1C' \
        -c 'set USE_CORE 0' -f target/rp2040.cfg -c 'adapter speed 1000' \
        -c 'gdb_port disabled' -c 'tcl_port disabled' -c 'telnet_port disabled' "$@"
  else
    openocd -c noinit -f interface/cmsis-dap.cfg -c 'adapter serial 5044466888A8CC1C' \
        -f target/rp2040.cfg -c 'adapter speed 1000' \
        -c 'gdb_port disabled' -c 'tcl_port disabled' -c 'telnet_port disabled' "$@"
  fi
}
fresh_config() {
  prev="$1"
  i=0
  while :; do
    root=/sys/bus/usb/devices/3-1
    if [ -r "$root/product" ] && [ -r "$root/devnum" ] && [ -r "$root/bConfigurationValue" ]; then
      fresh="$(cat "$root/devnum")"
      if [ "$fresh" != "$prev" ] && [ "$(cat "$root/bConfigurationValue")" = 1 ]; then return 0; fi
    fi
    i=$((i+1)); [ "$i" -lt 100 ] || stop "timeout waiting for fresh configured 3-1 generation after $prev"
    sleep .1
  done
}
echo "utc_start=$(date -u +%FT%TZ)"
openocd --version
picotool version
base64 -d "$src/t016_bootsel.bin.b64" > bootsel.bin
cp "$src/rom-idle.py" .
cp "$share/t007-acquire.py" watcher.py
cp "$share/t019-sram.tcl" .
cp "$share/t017-rom-guard.py" rom-guard.py
cat > input.sha256 <<'HASH'
a31c7b86759fd168ab445cc0df2ce33eb6be39be9d5380e1a77b9875d13cb750  bootsel.bin
5b5fbcc9501458d56fccce3d81132ec09b9b01bbbc048a969f204f5feca42754  rom-idle.py
05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9  watcher.py
d09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  rom-guard.py
492d1cf19c4b195fa456f6cb0868faf6130d282d81c6821957bf2aef19db9c89  t019-sram.tcl
3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg
HASH
sha256sum -c input.sha256
sha256sum bootsel.bin rom-idle.py watcher.py t019-sram.tcl rom-guard.py "$share/t019-run.sh"
[ "$(wc -c < bootsel.bin)" -eq 64 ] || stop "incorrect helper size"
before="$(ident 3-1)"; probe="$(ident 3-2)"
echo "before 3-1: $before"; echo "before 3-2: $probe"
case "$before" in
  3\|[0-9]*\|cafe:4009\|5044187858B16B0C\|'miniMIDI two-run diagnostic d1-yd4m-t074-v1') ;;
  *) stop "wrong incumbent D1 identity" ;;
esac
case "$probe" in
  3\|[0-9]*\|2e8a:000c\|5044466888A8CC1C\|'Debugprobe on Pico (CMSIS-DAP)') ;;
  *) stop "wrong Zero probe identity" ;;
esac
predev="$(cat /sys/bus/usb/devices/3-1/devnum)"
[ "$(cat /sys/bus/usb/devices/3-1/bConfigurationValue)" = 1 ] || stop "D1 is not configured in host sysfs"
cat /sys/bus/usb/devices/3-1/descriptors > pre-d1-descriptors.bin
od -An -v -tx1 pre-d1-descriptors.bin > pre-d1-descriptors.hex
python3 -u watcher.py watch --seconds 40 > "$dest/usb-events.jsonl" 2> "$dest/watch.stderr" &
watchpid=$!
i=0
while ! grep -q '"kind":"watch-ready"' "$dest/usb-events.jsonl"; do
  kill -0 "$watchpid" 2>/dev/null || stop "watcher exited before ready"
  i=$((i+1)); [ "$i" -lt 50 ] || stop "watcher failed to become ready"
  sleep .1
done
head -n 1 "$dest/usb-events.jsonl"
grep -m1 '"kind":"watch-ready"' "$dest/usb-events.jsonl" | grep -q '"bound":true' || stop "event watcher did not bind before intended reset"
[ "$before" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "USB tuple changed before SRAM stage"
phase=fresh-reset-halt-sram-stage-readback
ocd both -f ./t019-sram.tcl -c t019_stage > "$dest/openocd-stage.log" 2>&1 && rc=0 || rc=$?
echo "OpenOCD stage exit=$rc"
cat "$dest/openocd-stage.log"
[ "$rc" -eq 0 ] || stop "SRAM-stage guard/command failed; no resume"
grep -q 'T019_SRAM_DUMP_DONE' "$dest/openocd-stage.log" || stop "missing SRAM dump completion"
[ "$(wc -c < sram-readback.bin)" -eq 64 ] || stop "wrong SRAM readback size"
cmp bootsel.bin sram-readback.bin
printf '%s\n' 'a31c7b86759fd168ab445cc0df2ce33eb6be39be9d5380e1a77b9875d13cb750  sram-readback.bin' | sha256sum -c -
sha256sum sram-readback.bin
echo 'exact SRAM readback cmp passed (64 bytes only)'
[ "$probe" = "$(ident 3-2)" ] || stop "probe changed before core0 launch"
if [ -e /sys/bus/usb/devices/3-1/idVendor ]; then
  [ "$before" = "$(ident 3-1)" ] || stop "unexpected new 3-1 tuple before core0 launch"
else
  echo "old D1 no longer enumerated after the intentional reset halt; probe unchanged"
fi
phase=separate-core0-resume
ocd core0 -f ./t019-sram.tcl -c t019_enter > "$dest/openocd-resume.log" 2>&1 && rc=0 || rc=$?
echo "OpenOCD separate core0 resume exit=$rc"
cat "$dest/openocd-resume.log"
[ "$rc" -eq 0 ] || stop "core0 launch failed"
grep -q 'T019_RESUME_RETURNED' "$dest/openocd-resume.log" || stop "resume did not complete"
phase=fresh-ROM-identity-and-idle
fresh_config "$predev"
rom="$(ident 3-1)"
echo "fresh ROM 3-1: $rom"
[ "$probe" = "$(ident 3-2)" ] || stop "Zero changed during ROM entry"
lsusb -s "$(printf '003:%03d' "$fresh")" -v > "$dest/rom-lsusb-v.txt" 2>&1
python3 -B rom-guard.py "$predev" > "$dest/rom-tuple.json"
cat "$dest/rom-tuple.json"
read -r romdev romserial iface < rom-args.txt
[ "$romdev" = "$fresh" ] && [ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "ROM/probe identity changed before idle check"
python3 -B rom-idle.py --address "$romdev" --serial "$romserial" --interface "$iface" > "$dest/rom-idle.json" 2> "$dest/rom-idle.stderr" && irc=0 || irc=$?
echo "exact CMD_STATUS IN exit=$irc"
cat "$dest/rom-idle.json" "$dest/rom-idle.stderr"
[ "$irc" -eq 0 ] || stop "missing fresh idle reply; no reboot"
[ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "changed tuple after idle; no reboot"
phase=separate-guarded-ROM-return
picotool reboot -a --bus 3 --address "$romdev" --vid 0x2e8a --pid 0x0003 --ser "$romserial" > "$dest/picotool-reboot.log" 2>&1 && rrc=0 || rrc=$?
echo "separate no-write picotool reboot exit=$rrc"
cat "$dest/picotool-reboot.log"
[ "$rrc" -eq 0 ] || stop "ROM return failed; no retry"
fresh_config "$romdev"
post="$(ident 3-1)"
echo "returned 3-1: $post"
echo "unchanged probe check 3-2: $(ident 3-2)"
[ "$fresh" != "$predev" ] || stop "returned D1 was not a new generation"
[ "$post" = "3|$fresh|cafe:4009|5044187858B16B0C|miniMIDI two-run diagnostic d1-yd4m-t074-v1" ] || stop "wrong fresh app"
[ "$probe" = "$(ident 3-2)" ] || stop "Zero changed during return"
lsusb -s "$(printf '003:%03d' "$fresh")" -v > "$dest/returned-d1-lsusb-v.txt" 2>&1
cat /sys/bus/usb/devices/3-1/descriptors > post-d1-descriptors.bin
od -An -v -tx1 post-d1-descriptors.bin > post-d1-descriptors.hex
cmp pre-d1-descriptors.bin post-d1-descriptors.bin
echo "D1 descriptor bytes match pre/post; not a flash-byte comparison"
wait "$watchpid" && mrc=0 || mrc=$?
watchpid=
echo "watcher exit=$mrc; event delivery must be evaluated separately"
phase=no-write-roundtrip-observed
echo 'T019 PASS qualified entry/idle/no-write return; no flash probe/erase/load, no flash-size/candidate claim'
