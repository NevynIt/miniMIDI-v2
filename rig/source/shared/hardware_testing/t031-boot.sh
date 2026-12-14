#!/bin/sh
# Offline-staged T031. Future separate PM approval required. No collector invocation here.
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
old="$share/T031-rom-load-native"
dest="$share/T031-boot-native"
mkdir "$dest"
work="$(mktemp -d)"
exec 3>&1
phase=guard
cleanup() {
  rc=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/return.log"
  for f in rom-descriptors.hex; do
    if [ -f "$work/$f" ]; then cp "$work/$f" "$dest/$f"; fi
  done
  rm -rf "$work"
  cat "$dest/return.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$work"
exec >> "$dest/return.log" 2>&1
stop() { echo "T031 STOP: $*"; exit 1; }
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
cp "$share/t031-identity.py" .
cp "$share/t031-linked-descriptors.hex" .
cp "$share/t026-collect.py" collector.py
printf '%s\n' 'd09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  t017-rom-guard.py' \
              '3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg' \
              '7cb13fa4cd7362c1184911b47f17cabef9074b5db3f31dbde4b2db041a60c3e6  t031-identity.py' \
              '43838a3564ffc3317c07c9620c27e699860c8b13de446fe512e09fecc0a2c9fb  t031-linked-descriptors.hex' \
              'feff654b0cfa1bcf7be39349d0bff41a6bc978d8ae08ab61f3c7261d19daad5c  collector.py' | sha256sum -c -
before="$(ident 3-1)"; probe="$(ident 3-2)"
predev="$(cat "$old/prior-smoke-address")"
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
[ "$after" = "3|$newdev|cafe:4009|5044187858B16B0C|MiniMIDI V2 Reentry YD r2v1" ] || stop "wrong fresh app"
[ "$probe" = "$(ident 3-2)" ] || stop "probe changed after reset"
# Wait only for kernel-cached interface string nodes to appear, then check exact bytes once.
i=0
until [ -r /sys/bus/usb/devices/3-1/3-1:1.0/interface ] && [ -r /sys/bus/usb/devices/3-1/3-1:1.2/interface ]; do
  [ "$after" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed while waiting for descriptor projections"
  i=$((i+1)); [ "$i" -lt 100 ] || stop "same-parent kernel interface strings did not appear"
  sleep .1
done
python3 -I -B t031-identity.py r2-after "$newdev" t031-linked-descriptors.hex "$dest"
[ "$after" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed across current exact descriptor reads"
phase=exact-r2v1-native-identity-observed-no-traffic
echo 'T031 boot reached exact r2v1 identity; no collector, extra reset, or endpoint open in this invocation.'
touch "$dest/boot-identity-pass"
