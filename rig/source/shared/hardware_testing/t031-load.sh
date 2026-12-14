#!/bin/sh
# T031 staged offline for a future T029 live release. Do not execute until PM specifically releases it.
# One ROM verify-load only; no reboot in this wrapper.
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
src="$TINYRIG_SHARED/environment/T016"
dest="$share/T031-rom-load-native"
mkdir "$dest"
work="$(mktemp -d)"
exec 3>&1
phase=preflight
cleanup() {
  rc=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/verified-load.log"
  for f in pre-smoke-descriptors.hex sram-readback.bin rom-descriptors.hex rom-args.txt post-d1-descriptors.hex; do
    if [ -f "$work/$f" ]; then
      if [ "$f" = sram-readback.bin ]; then base64 "$work/$f" > "$dest/$f.b64"
      else cp "$work/$f" "$dest/$f"; fi
    fi
  done
  rm -rf "$work"
  tail -n 55 "$dest/verified-load.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$work"
exec >> "$dest/verified-load.log" 2>&1
stop() { echo "T031 STOP: $*"; exit 1; }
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
pv="$(picotool version)"
echo "$pv"
case "$pv" in 'picotool v2.2.0 '*) ;; *) stop "wrong picotool version" ;; esac
echo 'T020 host event gap persists; no additional transition or claimed observer coverage.'
base64 -d "$src/t016_bootsel.bin.b64" > bootsel.bin
cp "$src/rom-idle.py" .
base64 -d "$TINYRIG_SHARED/builder/T029-5349e8089ef9.uf2.b64" > candidate.uf2
cp "$share/t031-audit.py" .
cp "$TINYRIG_SHARED/builder/T029-5349e8089ef9-build-manifest.json" build-manifest.json
cp "$share/t031-identity.py" .
cp "$share/t013-check-load.py" .
cp "$share/t026-collect.py" collector.py
cp "$share/t019-sram.tcl" .
cp "$share/t017-rom-guard.py" rom-guard.py
cat > input.sha256 <<'HASH'
a31c7b86759fd168ab445cc0df2ce33eb6be39be9d5380e1a77b9875d13cb750  bootsel.bin
5b5fbcc9501458d56fccce3d81132ec09b9b01bbbc048a969f204f5feca42754  rom-idle.py
feff654b0cfa1bcf7be39349d0bff41a6bc978d8ae08ab61f3c7261d19daad5c  collector.py
15cb236fba9a251d4cfaa5c149e25263f67c83f9ea33bff928eddf7429c47b6c  candidate.uf2
a72e62b67812a67468acd0cdcc56fdd015656fd868d28f4080d61c4d736205d2  build-manifest.json
ccd38fd9c4b60539531c22181b9af660254c57ddf929ea34eac807a36957cd63  t031-audit.py
7cb13fa4cd7362c1184911b47f17cabef9074b5db3f31dbde4b2db041a60c3e6  t031-identity.py
597997305d5b7b786a37a10acd18d9c95a8b492e85d6499e6d58c471b9dd4ff5  t013-check-load.py
d09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  rom-guard.py
492d1cf19c4b195fa456f6cb0868faf6130d282d81c6821957bf2aef19db9c89  t019-sram.tcl
3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg
HASH
sha256sum -c input.sha256
python3 -I -B t031-audit.py --uf2-only candidate.uf2
sha256sum bootsel.bin rom-idle.py collector.py t019-sram.tcl rom-guard.py candidate.uf2 t031-audit.py t031-identity.py t013-check-load.py "$share/t031-load.sh"
echo 'UF2 payload [0x10000000,0x10008700) verified offline; proposed stock erase/program [0x10000000,0x10009000), with 2,304 unverified zero tail bytes.' 
[ "$(wc -c < bootsel.bin)" -eq 64 ] || stop "incorrect helper size"
before="$(ident 3-1)"; probe="$(ident 3-2)"
echo "before 3-1: $before"; echo "before 3-2: $probe"
case "$before" in
  3\|59\|cafe:4009\|5044187858B16B0C\|'MiniMIDI V2 Slice 1 YD v1') ;;
  *) stop "wrong current T013 smoke identity/generation" ;;
esac
case "$probe" in
  3\|42\|2e8a:000c\|5044466888A8CC1C\|'Debugprobe on Pico (CMSIS-DAP)') ;;
  *) stop "wrong Zero probe identity" ;;
esac
predev="$(cat /sys/bus/usb/devices/3-1/devnum)"
[ "$(cat /sys/bus/usb/devices/3-1/bConfigurationValue)" = 1 ] || stop "T013 smoke is not configured in host sysfs"
python3 -I -B t031-identity.py smoke-before "$predev" "$share/T013-traffic-native/fresh-descriptors.hex" "$dest"
cat /sys/bus/usb/devices/3-1/descriptors > pre-smoke-descriptors.bin
od -An -v -tx1 pre-smoke-descriptors.bin > pre-smoke-descriptors.hex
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
  echo "old T013 smoke no longer enumerated after the intentional reset halt; probe unchanged"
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
python3 -I -B rom-guard.py "$predev" > "$dest/rom-tuple.json"
cat "$dest/rom-tuple.json"
read -r romdev romserial iface < rom-args.txt
[ "$romserial" = "E0C9125B0D9B" ] || stop "unexpected fresh ROM descriptor serial"
cmp rom-descriptors.hex "$share/T019-native/rom-descriptors.hex" || stop "fresh ROM descriptor body differs from qualified T019 ROM"
[ "$romdev" = "$fresh" ] && [ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "ROM/probe identity changed before idle check"
python3 -I -B rom-idle.py --address "$romdev" --serial "$romserial" --interface "$iface" > "$dest/rom-idle.json" 2> "$dest/rom-idle.stderr" && irc=0 || irc=$?
echo "exact CMD_STATUS IN exit=$irc"
cat "$dest/rom-idle.json" "$dest/rom-idle.stderr"
[ "$irc" -eq 0 ] || stop "missing fresh idle reply; no reboot"
[ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "changed tuple after idle; no write"
printf '%s\n' '15cb236fba9a251d4cfaa5c149e25263f67c83f9ea33bff928eddf7429c47b6c  candidate.uf2' | sha256sum -c -
[ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed immediately before writer"
phase=one-stock-verify-load
echo "one stock picotool load -v candidate.uf2 --bus 3 --address $romdev --vid 0x2e8a"
picotool load -v candidate.uf2 --bus 3 --address "$romdev" --vid 0x2e8a > "$dest/picotool-load-raw.log" 2>&1 && wrc=0 || wrc=$?
echo "picotool load -v exit=$wrc"
wc -c "$dest/picotool-load-raw.log"
[ "$wrc" -eq 0 ] || stop "stock verify-load failed; no reboot or retry"
python3 -I -B t013-check-load.py "$dest/picotool-load-raw.log"
[ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "post-load ROM/Zero tuple changed"
cp rom-descriptors.hex before-load-rom-descriptors.hex
python3 -I -B rom-guard.py "$predev" > "$dest/post-load-rom-tuple.json"
cmp before-load-rom-descriptors.hex rom-descriptors.hex
cmp "$dest/rom-tuple.json" "$dest/post-load-rom-tuple.json"
cat "$dest/post-load-rom-tuple.json"
printf '%s\n' "$rom" > "$dest/exact-post-load-rom"
printf '%s\n' "$probe" > "$dest/exact-zero"
printf '%s\n' "$predev" > "$dest/prior-smoke-address"
phase=verified-load-only-still-ROM
echo 'T031 VERIFIED_LOAD_ONLY: 34,560 UF2 bytes verified; additional 2,304 zero tail bytes not verified; no reboot.'
touch "$dest/verify-pass"
