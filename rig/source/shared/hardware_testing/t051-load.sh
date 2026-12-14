#!/bin/sh
# T051 PM #1002 exact T041 verify-load only; no boot/capture in this invocation.
# One ROM verify-load only; no reboot in this wrapper.
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
src="$TINYRIG_SHARED/environment/T016"
dest="$share/T051-load-native"
mkdir "$dest"
work="$(mktemp -d)"
exec 3>&1
phase=preflight
cleanup() {
  rc=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/verified-load.log"
  for f in pre-r2-descriptors.hex sram-readback.bin rom-descriptors.hex rom-args.txt post-d1-descriptors.hex; do
    if [ -f "$work/$f" ]; then
      if [ "$f" = sram-readback.bin ]; then base64 "$work/$f" > "$dest/$f.b64"
      else cp "$work/$f" "$dest/$f"; fi
    fi
  done
  rm -rf "$work"
  tail -n 62 "$dest/verified-load.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$work"
exec >> "$dest/verified-load.log" 2>&1
stop() { echo "T051 STOP: $*"; exit 1; }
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
B="$TINYRIG_SHARED/builder"
A="$TINYRIG_SHARED/architect"
base64 -d "$B/T041-2f07b0374fce.uf2.b64" > candidate.uf2
base64 -d "$B/T041-2f07b0374fce-usb-descriptors.b64" > pcm-descriptors.bin
cp "$share/t046-audit.py" .
cp "$B/T041-2f07b0374fce-build-manifest.json" build-manifest.json
cp "$A/T034-release.json" release.json
cp "$A/T034-pcm1.json" oracle.json
cat "$share/t046-collector-v3.elf.b64.part0" "$share/t046-collector-v3.elf.b64.part1" | base64 -d > pcm-collector
chmod 700 pcm-collector
cp "$share/t031-identity.py" .
cp "$share/t013-check-load.py" .
cp "$share/t038-collector-v3.c" collector.c
cp "$share/t019-sram.tcl" .
cp "$share/t017-rom-guard.py" rom-guard.py
cat > input.sha256 <<'HASH'
a31c7b86759fd168ab445cc0df2ce33eb6be39be9d5380e1a77b9875d13cb750  bootsel.bin
5b5fbcc9501458d56fccce3d81132ec09b9b01bbbc048a969f204f5feca42754  rom-idle.py
68b4666c012647fb50a43b631c8d8fad925c1ed260cf17aefbc709ae80d99b3c  collector.c
39f931ab64b69587bbb094da23bf3263a78a114c10fdfc17d0d0c36786fe9882  pcm-collector
4e2a2f42ca1c4edb333a4686b658b759293c3c6d431e936365f6b8dd541002bd  candidate.uf2
eea95a042dc98ec1320ca0083e4f5b1f46dfd949c82c3fc6b110b71854b61473  build-manifest.json
3d190429ba80140113571705cbefa84691877225e678bf4fe0b6aad877975189  pcm-descriptors.bin
e06013ba0e22927ab1e9bbe14e12114f9e0df81181373e755053a10d341918b7  t046-audit.py
e908a0de85089ecb7feee028d49c72f205284f59568f5c9b5aecc8b9d65714b3  release.json
75910e4d4e3feb6c3a4b025b331f8309f3883800f9cc8da69c2969fd1cea6f95  oracle.json
60f73fc60399cf9335c3ddf04ec8627493a6fa6baa5e6197900e596e7443057f  /usr/bin/openocd
5ed9c067fe55b6c0ea04a8d9c1dd078a6afd4b8cafafcde39da211bcc175c657  /usr/share/openocd/scripts/interface/cmsis-dap.cfg
aad132008735bbafea3d18a304632c638f0fb99bfc19530c9f577eda2b10410a  /usr/share/openocd/scripts/target/swj-dp.tcl
7cb13fa4cd7362c1184911b47f17cabef9074b5db3f31dbde4b2db041a60c3e6  t031-identity.py
597997305d5b7b786a37a10acd18d9c95a8b492e85d6499e6d58c471b9dd4ff5  t013-check-load.py
d09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  rom-guard.py
492d1cf19c4b195fa456f6cb0868faf6130d282d81c6821957bf2aef19db9c89  t019-sram.tcl
3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg
HASH
sha256sum -c input.sha256
python3 -I -B t046-audit.py candidate.uf2 build-manifest.json pcm-descriptors.bin release.json oracle.json > "$dest/artifact-audit.txt"
cat "$dest/artifact-audit.txt"
[ "$(command -v openocd)" = /usr/bin/openocd ] || stop 'unexpected tool executable'
sha256sum "$share/t051-load.sh"
phase=native-abi-before-any-target-change
uname -m > "$dest/abi-platform.txt"
getconf GNU_LIBC_VERSION >> "$dest/abi-platform.txt"
cat "$dest/abi-platform.txt"
./pcm-collector --abi-check > "$dest/abi-check.log" 2>&1 && arc=0 || arc=$?
cat "$dest/abi-check.log"
[ "$arc" -eq 0 ] || stop 'native loader/libusb ABI check failed, no target change'
grep -Eq '^libusb 1[.]0[.]26[.][0-9]+ API 0x01000109 [(]no init/open[)]$' "$dest/abi-check.log" || stop 'unqualified ABI output'
phase=exact-T049-current-app
P="$share/T049-native"
sha256sum -c <<CHECK
e942da6b19ac8e420b04c7977f3fcd0532e6354f086d2a0fbfbcbcb9329e175b  $P/fresh-generation-system.json
2f608ae73b67a46f14afd2841a6c445a697c815b0d46d98fccfd45eab44e7dc1  $P/probe-after.json
1341b4f1fe46f3a5539499094847090a89d727c5950e324cd60190a6e0ce7a45  $P/recovery.log
c96214a3cd1861e653b773d7f541ed21751795ab17979e473263b6186f018c49  $P/runner-status.txt
227797fcc3136c9552b4a5a74089fc31849bbdc7f9830b5b791100107f79da05  $share/T019-native/rom-descriptors.hex
CHECK
grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$P/runner-status.txt" || stop 'T049 receipt not clean'
[ "$(wc -c < bootsel.bin)" -eq 64 ] || stop "incorrect helper size"
before="$(ident 3-1)"; probe="$(ident 3-2)"
echo "before 3-1: $before"; echo "before 3-2: $probe"
case "$before" in
  3\|63\|cafe:4009\|5044187858B16B0C\|'MiniMIDI V2 Reentry YD r2v1') ;;
  *) stop "wrong current T049 r2v1 identity/generation" ;;
esac
case "$probe" in
  3\|42\|2e8a:000c\|5044466888A8CC1C\|'Debugprobe on Pico (CMSIS-DAP)') ;;
  *) stop "wrong Zero probe identity" ;;
esac
predev="$(cat /sys/bus/usb/devices/3-1/devnum)"
[ "$(cat /sys/bus/usb/devices/3-1/bConfigurationValue)" = 1 ] || stop "T049 r2v1 is not configured in host sysfs"
[ "$(stat -Lc '%i' /sys/bus/usb/devices/3-1)" = 1383902 ] &&
  [ "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/063)" = '7:2877:bd:13e' ] &&
  [ "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)" = '158:458308' ] &&
  [ "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/042)" = '7:2425:bd:129' ] || stop 'T049 app or Zero instance changed'
python3 -I -B t031-identity.py r2-after "$predev" "$P/r2-after-descriptors.hex" "$dest"
cmp "$dest/r2-after-identity.json" "$P/r2-after-identity.json"
cmp "$dest/r2-after-interface-0.txt" "$P/r2-after-interface-0.txt"
cmp "$dest/r2-after-interface-2.txt" "$P/r2-after-interface-2.txt"
cat /sys/bus/usb/devices/3-1/descriptors > pre-smoke-descriptors.bin
od -An -v -tx1 pre-smoke-descriptors.bin > pre-r2-descriptors.hex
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
  echo "old T049 r2v1 no longer enumerated after the intentional reset halt; probe unchanged"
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
python3 -I -B rom-guard.py "$predev" > "$dest/rom-tuple.json"
cat "$dest/rom-tuple.json"
read -r romdev romserial iface < rom-args.txt
[ "$romserial" = "E0C9125B0D9B" ] || stop "unexpected fresh ROM descriptor serial"
cmp rom-descriptors.hex "$share/T019-native/rom-descriptors.hex" || stop "fresh ROM descriptor body differs from qualified T019 ROM"
[ "$romdev" = "$fresh" ] && [ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "ROM/probe identity changed before idle check"
rom_node="$(printf '/dev/bus/usb/003/%03d' "$romdev")"
rom_instance="$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-1)"
rom_nodeid="$(stat -Lc '%d:%i:%t:%T' "$rom_node")"
rom_and_probe_instance() {
  [ "$rom_instance" = "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-1)" ] &&
  [ "$rom_nodeid" = "$(stat -Lc '%d:%i:%t:%T' "$rom_node")" ] &&
  [ "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)" = '158:458308' ] &&
  [ "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/042)" = '7:2425:bd:129' ]
}
rom_and_probe_instance || stop "ROM/probe instance mismatch"
python3 -I -B rom-idle.py --address "$romdev" --serial "$romserial" --interface "$iface" > "$dest/rom-idle.json" 2> "$dest/rom-idle.stderr" && irc=0 || irc=$?
echo "exact CMD_STATUS IN exit=$irc"
cat "$dest/rom-idle.json" "$dest/rom-idle.stderr"
[ "$irc" -eq 0 ] || stop "missing fresh idle reply; no reboot"
[ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "changed tuple after idle; no write"
printf '%s\n' '4e2a2f42ca1c4edb333a4686b658b759293c3c6d431e936365f6b8dd541002bd  candidate.uf2' | sha256sum -c -
[ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed immediately before writer"
rom_and_probe_instance || stop "ROM/probe instance changed before write"
phase=one-stock-verify-load
echo "one stock picotool load -v candidate.uf2 --bus 3 --address $romdev --vid 0x2e8a"
picotool load -v candidate.uf2 --bus 3 --address "$romdev" --vid 0x2e8a > "$dest/picotool-load-raw.log" 2>&1 && wrc=0 || wrc=$?
echo "picotool load -v exit=$wrc"
wc -c "$dest/picotool-load-raw.log"
[ "$wrc" -eq 0 ] || stop "stock verify-load failed; no reboot or retry"
python3 -I -B t013-check-load.py "$dest/picotool-load-raw.log"
python3 -I -B - "$dest/picotool-load-raw.log" <<'PYOUT'
import re,sys
from pathlib import Path
raw=Path(sys.argv[1]).read_bytes().decode("utf8","strict")
lines=[x.strip() for x in raw.replace("\r","\n").splitlines() if x.strip()]
assert lines[-1]=="OK" and all(re.fullmatch(r"(?:Loading into Flash|Verifying Flash):[ ]*\[[= ]+\][ ]*[0-9]{1,3}%",x)
                                for x in lines[:-1]), "unexpected native writer stdout/stderr diagnostic"
print(f"Entire raw writer log reviewed: {len(lines)-1} progress lines, final OK, no other output")
PYOUT
[ "$rom" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "post-load ROM/Zero tuple changed"
cp rom-descriptors.hex before-load-rom-descriptors.hex
python3 -I -B rom-guard.py "$predev" > "$dest/post-load-rom-tuple.json"
cmp before-load-rom-descriptors.hex rom-descriptors.hex
cmp "$dest/rom-tuple.json" "$dest/post-load-rom-tuple.json"
cat "$dest/post-load-rom-tuple.json"
rom_and_probe_instance || stop "ROM/probe instance changed after verify"
printf '%s\n' "$rom_instance" "$rom_nodeid" > "$dest/exact-post-load-rom-instance"
printf '%s\n' "$rom" > "$dest/exact-post-load-rom"
printf '%s\n' "$probe" > "$dest/exact-zero"
printf '%s\n' "$predev" > "$dest/prior-r2-address"
phase=verified-load-only-still-ROM
echo 'T051 VERIFIED_LOAD_ONLY: full 24,576 UF2 bytes verified, sectors 0–5, 0 extra sector tail; no reboot.'
touch "$dest/verify-pass"
