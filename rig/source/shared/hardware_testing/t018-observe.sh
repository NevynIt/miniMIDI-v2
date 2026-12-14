#!/bin/sh
# T018: capture one operator action, no flash. Return is a separate invocation.
set -eu
umask 077
export LC_ALL=C
mode="${1:?entry or return required}"
share="$TINYRIG_SHARED/hardware_testing"
dest="$share/T018-native"
if [ "$mode" = entry ]; then mkdir "$dest"; elif [ "$mode" = return ]; then
  test -f "$dest/rom-idle.json" && test -f "$dest/entry-pass" && test ! -e "$dest/return.log"
else exit 2; fi
if [ "$mode" = return ]; then
  : "${2:?operator completion/released receipt required}"
fi
work="$(mktemp -d)"
exec 3>&1
watchpid=
phase=preflight
cleanup() {
  rc=$?
  trap - EXIT
  if [ -n "$watchpid" ]; then wait "$watchpid" || :; fi
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/$mode.log"
  for f in pre-d1-descriptors.hex rom-descriptors.hex rom-args.txt post-d1-descriptors.hex; do
    if [ -f "$work/$f" ]; then cp "$work/$f" "$dest/$f"; fi
  done
  rm -rf "$work"
  tail -n 40 "$dest/$mode.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$work"
exec >> "$dest/$mode.log" 2>&1
stop() { echo "T018 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
setup_watch() {
  python3 -u watcher.py watch --seconds "$1" > "$dest/$mode-events.jsonl" 2> "$dest/$mode-watch.stderr" &
  watchpid=$!
  j=0
  until grep -q '"kind":"watch-ready"' "$dest/$mode-events.jsonl"; do
    kill -0 "$watchpid" 2>/dev/null || stop "event watcher exited before ready"
    j=$((j+1)); [ "$j" -lt 50 ] || stop "watcher did not start"
    sleep .1
  done
  head -n 1 "$dest/$mode-events.jsonl"
}
finish_watch() {
  wait "$watchpid" && mrc=0 || mrc=$?
  watchpid=
  echo "watcher exit=$mrc; qualification separate"
}
fresh_config() {
  prev="$1"
  limit="$2"
  while [ "$(date -u +%s)" -le "$limit" ]; do
    root=/sys/bus/usb/devices/3-1
    if [ -r "$root/product" ] && [ -r "$root/devnum" ] && [ -r "$root/bConfigurationValue" ]; then
      fresh="$(cat "$root/devnum")"
      if [ "$fresh" != "$prev" ] && [ "$(cat "$root/bConfigurationValue")" = 1 ]; then return 0; fi
    fi
    sleep .15
  done
  stop "timeout waiting for fresh configured 3-1 after $prev"
}
echo "utc_start=$(date -u +%FT%TZ)"
cp "$share/t007-acquire.py" watcher.py
cp "$TINYRIG_SHARED/environment/T016/rom-idle.py" .
cp "$share/t018-rom-guard.py" .
printf '%s\n' '05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9  watcher.py' \
              '5b5fbcc9501458d56fccce3d81132ec09b9b01bbbc048a969f204f5feca42754  rom-idle.py' | sha256sum -c -
sha256sum "$share/t018-observe.sh" t018-rom-guard.py
if [ "$mode" = entry ]; then
  pre="$(ident 3-1)"; probe="$(ident 3-2)"
  echo "before 3-1: $pre"; echo "before 3-2: $probe"
  case "$pre" in
    3\|[0-9]*\|cafe:4009\|5044187858B16B0C\|'miniMIDI two-run diagnostic d1-yd4m-t074-v1') ;;
    *) stop "wrong original D1" ;;
  esac
  case "$probe" in
    3\|[0-9]*\|2e8a:000c\|5044466888A8CC1C\|'Debugprobe on Pico (CMSIS-DAP)') ;;
    *) stop "wrong Zero probe" ;;
  esac
  predev="$(cat /sys/bus/usb/devices/3-1/devnum)"
  [ "$(cat /sys/bus/usb/devices/3-1/bConfigurationValue)" = 1 ] || stop "D1 not configured in host sysfs"
  cat /sys/bus/usb/devices/3-1/descriptors > pre-d1-descriptors.bin
  od -An -v -tx1 pre-d1-descriptors.bin > pre-d1-descriptors.hex
  printf '%s\n' "$predev" > "$dest/d1-pre-address"
  printf '%s\n' "$probe" > "$dest/exact-probe"
  setup_watch 120
  grep -m1 '"kind":"watch-ready"' "$dest/entry-events.jsonl" | grep -q '"bound":true' || stop "watcher did not bind; no READY"
  [ "$pre" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "pre-READY identities changed"
  until_epoch=$(($(date -u +%s) + 75))
  until_utc="$(date -u -d "@$until_epoch" +%FT%TZ)"
  phase=wait-operator-fresh-ROM
  printf 'READY until %s (inclusive)\n' "$until_utc" > "$dest/ready.tmp"
  mv "$dest/ready.tmp" "$dest/ready.txt"
  cat "$dest/ready.txt"
  fresh_config "$predev" "$((until_epoch+5))"
  phase=fresh-ROM-identity-and-idle
  rom="$(ident 3-1)"
  echo "fresh ROM 3-1: $rom"
  [ "$probe" = "$(ident 3-2)" ] || stop "Zero changed during physical entry"
  lsusb -s "$(printf '003:%03d' "$fresh")" -v > "$dest/rom-lsusb-v.txt" 2>&1
  python3 -B t018-rom-guard.py "$predev" > "$dest/rom-tuple.json"
  cat "$dest/rom-tuple.json"
  read -r romdev romserial iface < rom-args.txt
  [ "$romdev" = "$fresh" ] && [ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed before idle"
  python3 -B rom-idle.py --address "$romdev" --serial "$romserial" --interface "$iface" > "$dest/rom-idle.json" 2> "$dest/rom-idle.stderr" && irc=0 || irc=$?
  echo "read-only CMD_STATUS IN exit=$irc"
  cat "$dest/rom-idle.json" "$dest/rom-idle.stderr"
  [ "$irc" -eq 0 ] || stop "fresh idle guard failed; no return"
  [ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed after idle"
  printf '%s\n' "$rom" > "$dest/exact-rom"
  cp rom-args.txt "$dest/rom-args.txt"
  cp pre-d1-descriptors.hex "$dest/pre-d1-descriptors.hex"
  phase=guarded-ROM-idle-observed
  echo 'T018 fresh ROM idle observed; no reboot, flash or MSC use in entry phase.'
  touch "$dest/entry-pass"
  finish_watch
else
  printf 'Physical completion/released receipt: %s\n' "$2"
  predev="$(cat "$dest/d1-pre-address")"; probe="$(cat "$dest/exact-probe")"; rom="$(cat "$dest/exact-rom")"
  read -r romdev romserial iface < "$dest/rom-args.txt"
  echo "guarded ROM 3-1: $(ident 3-1)"
  echo "guarded Zero 3-2: $(ident 3-2)"
  [ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "fresh idle session no longer matches"
  python3 -B t018-rom-guard.py "$predev" > "$dest/return-rom-tuple.json"
  cmp rom-descriptors.hex "$dest/rom-descriptors.hex"
  setup_watch 22
  [ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed before approved no-write return"
  phase=separate-no-write-ROM-return
  picotool reboot -a --bus 3 --address "$romdev" --vid 0x2e8a --pid 0x0003 --ser "$romserial" > "$dest/picotool-reboot.log" 2>&1 && rrc=0 || rrc=$?
  echo "separate picotool reboot exit=$rrc"
  cat "$dest/picotool-reboot.log"
  [ "$rrc" -eq 0 ] || stop "no-write return failed; no retry"
  fresh_config "$romdev" "$(($(date -u +%s)+12))"
  after="$(ident 3-1)"
  echo "returned 3-1: $after"
  echo "final 3-2: $(ident 3-2)"
  [ "$fresh" != "$predev" ] || stop "D1 return not fresh"
  [ "$after" = "3|$fresh|cafe:4009|5044187858B16B0C|miniMIDI two-run diagnostic d1-yd4m-t074-v1" ] || stop "wrong fresh app"
  [ "$probe" = "$(ident 3-2)" ] || stop "probe changed during return"
  lsusb -s "$(printf '003:%03d' "$fresh")" -v > "$dest/returned-d1-lsusb-v.txt" 2>&1
  od -An -v -tx1 /sys/bus/usb/devices/3-1/descriptors > post-d1-descriptors.hex
  cmp "$dest/pre-d1-descriptors.hex" post-d1-descriptors.hex
  echo 'D1 descriptor bytes match pre/post; not a flash-byte comparison'
  finish_watch
  phase=roundtrip-observed
  echo 'T018 PASS physical entry/idle/no-write return; no flash or MSC commands issued'
fi
