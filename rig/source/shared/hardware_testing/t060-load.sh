#!/bin/sh
# T060 PM #1143 exact T057 verify-load only; no boot/capture in this invocation.
# One ROM verify-load only; no reboot in this wrapper.
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
src="$TINYRIG_SHARED/environment/T016"
dest="$share/T060-load-native"
mkdir "$dest"
work="$(mktemp -d)"
exec 3>&1
phase=preflight
cleanup() {
  rc=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/verified-load.log"
  for f in pre-pcm-descriptors.hex sram-readback.bin rom-descriptors.hex rom-args.txt post-d1-descriptors.hex; do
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
stop() { echo "T060 STOP: $*"; exit 1; }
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
base64 -d "$B/T057-907b644dc8dd.uf2.b64" > candidate.uf2
base64 -d "$B/T057-907b644dc8dd-usb-descriptors.b64" > linked-descriptors.bin
cp "$share/t058-audit.py" .
cp "$B/T057-907b644dc8dd-build-manifest.json" build-manifest.json
cp "$B/T057-907b644dc8dd-restore-ram-layout.json" restore-layout.json
cp "$A/T023-release.json" release.json
cp "$A/T023-oracle.json" oracle.json
cp "$A/T042-release.json" amend-release.json
cp "$A/T042-J2-v1.json" amend-oracle.json
cp "$A/T042-J2-v1.md" amend-doc.md
cp "$share/t058-liveness.py" collector.py
cp "$share/t043-collect.py" base.py
cp "$share/t007-acquire.py" t007-helper.py
cp "$share/t052-read.py" p1-anchor.py
cp "$share/t013-check-load.py" .
cp "$share/t019-sram.tcl" .
cp "$share/t017-rom-guard.py" rom-guard.py
cat > input.sha256 <<'HASH'
a31c7b86759fd168ab445cc0df2ce33eb6be39be9d5380e1a77b9875d13cb750  bootsel.bin
5b5fbcc9501458d56fccce3d81132ec09b9b01bbbc048a969f204f5feca42754  rom-idle.py
010633e2800aca52b7bc895b15ee569e8d9db43554ff3c7f08ee46012179bfd6  collector.py
d125ceb4f7e6cd299f3da0194deb32f9d94fb58cb46cc5fdf92e51d1b303bb0a  base.py
05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9  t007-helper.py
38629691d3045dc360dba76baa4aa9d3e11b694d150f0e12918ab5a17f0c5525  p1-anchor.py
5f37d94b0c33a058fa5bbfa8e1aa5d92a8ce8036f466785df9767a47af8dbebf  candidate.uf2
e2c0c342a00aa51c13644b55f1eaa7af6398b95abcf9c684ec0d0c87e64e2e72  build-manifest.json
83a5b9990d28bdf526187de642b5b50591378deae03ebd9c2e96bc50ffb95dfb  linked-descriptors.bin
f8493dc5f9396496306347230fcdc21fe330dc2d04cd99e12b82125337ce1fd8  restore-layout.json
d0de55f3070bf33d0a1ed48614a142284a5895061c4a93779f34f662042c47a8  t058-audit.py
297487434b3a7eb04b846f478d45cd0a6c3ec17939ae490d5eb1053af37e36a8  release.json
d6916e08968164f248729c9ce1c3419f7f8b0d7d861779127de4826b26f95599  oracle.json
f146d71e7864fad09d0c2d35b23f704313651015bc513c88ee1f743fe6614f04  amend-release.json
92f28eec3146117bf6b3bc668eab7d3943cf955cc6a3653fd7b1e9fd96dcd46c  amend-oracle.json
638ba5b6a0eb73806d4345362d829071d8de0e9e41b7a81084b978242122624a  amend-doc.md
60f73fc60399cf9335c3ddf04ec8627493a6fa6baa5e6197900e596e7443057f  /usr/bin/openocd
5ed9c067fe55b6c0ea04a8d9c1dd078a6afd4b8cafafcde39da211bcc175c657  /usr/share/openocd/scripts/interface/cmsis-dap.cfg
aad132008735bbafea3d18a304632c638f0fb99bfc19530c9f577eda2b10410a  /usr/share/openocd/scripts/target/swj-dp.tcl
597997305d5b7b786a37a10acd18d9c95a8b492e85d6499e6d58c471b9dd4ff5  t013-check-load.py
d09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  rom-guard.py
492d1cf19c4b195fa456f6cb0868faf6130d282d81c6821957bf2aef19db9c89  t019-sram.tcl
3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg
HASH
sha256sum -c input.sha256
python3 -I -B t058-audit.py candidate.uf2 build-manifest.json linked-descriptors.bin restore-layout.json > "$dest/artifact-audit.txt"
cat "$dest/artifact-audit.txt"
[ "$(command -v openocd)" = /usr/bin/openocd ] || stop 'unexpected tool executable'
sha256sum "$share/t051-load.sh"
phase=exact-T052-current-anchor
P="$share/T052-native"
sha256sum -c <<CHECK
d94abda7faeb2527f54fe8656e4dca1b518d652e2c1886b22d1646da1fa89b49  $P/capture.jsonl
c07c9d1e2328de44dd45367e6c670f72224cbe3f76b4d5d8fabe4cb9e603b6ea  $P/runner-status.txt
227797fcc3136c9552b4a5a74089fc31849bbdc7f9830b5b791100107f79da05  $share/T019-native/rom-descriptors.hex
3c6a48f7289f129bae097bcbd0a45459d5dfa7f92c76ee838745a8a433fdd9d7  $share/t060-boot-capture.sh
CHECK
grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$P/runner-status.txt" || stop 'T052 receipt not clean'
python3 -I -B - "$share" "$A" "$P" "$dest" <<'PYANCHOR'
from pathlib import Path
from types import SimpleNamespace
import json,sys,runpy
h,a,p,o=map(Path,sys.argv[1:])
pcm=runpy.run_path("p1-anchor.py")
i,z,strings,d,cfg,*_=pcm["load_inputs"](h,a)
x=pcm["snapshot"](z,i,d+cfg,strings)
r=[json.loads(line) for line in (p/"capture.jsonl").read_text().splitlines()]
last=next(x for x in r if x["kind"]=="binding" and x["phase"]=="final-post-close-passive")
assert x["ports"]==last["ports"], "current p1v1/Zero differs from exact T052 projection"
(o/"p1v1-before.json").write_text(json.dumps(x)+"\n")
v=runpy.run_path("collector.py")
b=v["load"]("base.py",v["BASE"],"t060_preflight_base")
v["inputs"](b,SimpleNamespace(release="release.json",oracle="oracle.json",amend_release="amend-release.json",
             amend_json="amend-oracle.json",amend_doc="amend-doc.md",manifest="build-manifest.json",descriptors="linked-descriptors.bin"))
print("T052 exact p1v1/Zero passive before and T058 native file-only dependencies match; no endpoint opens")
PYANCHOR
[ "$(wc -c < bootsel.bin)" -eq 64 ] || stop "incorrect helper size"
before="$(ident 3-1)"; probe="$(ident 3-2)"
echo "before 3-1: $before"; echo "before 3-2: $probe"
case "$before" in
  3\|65\|cafe:4009\|5044187858B16B0C\|'MiniMIDI V2 PCM IN YD p1v1') ;;
  *) stop "wrong current T052 p1v1 identity/generation" ;;
esac
case "$probe" in
  3\|42\|2e8a:000c\|5044466888A8CC1C\|'Debugprobe on Pico (CMSIS-DAP)') ;;
  *) stop "wrong Zero probe identity" ;;
esac
predev="$(cat /sys/bus/usb/devices/3-1/devnum)"
[ "$(cat /sys/bus/usb/devices/3-1/bConfigurationValue)" = 1 ] || stop 'p1v1 config changed'
[ "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-1)" = '158:1386981' ] &&
  [ "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/065)" = '7:2904:bd:140' ] &&
  [ "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)" = '158:458308' ] &&
  [ "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/042)" = '7:2425:bd:129' ] || stop 'T052 app/Zero instance changed'
cat /sys/bus/usb/devices/3-1/descriptors > pre-pcm-descriptors.bin
printf '%s\n' '3d190429ba80140113571705cbefa84691877225e678bf4fe0b6aad877975189  pre-pcm-descriptors.bin' | sha256sum -c -
od -An -v -tx1 pre-pcm-descriptors.bin > pre-pcm-descriptors.hex
[ "$before" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop 'tuple changed before SRAM stage'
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
  echo "old T052 p1v1 no longer enumerated after the intentional reset halt; probe unchanged"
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
printf '%s\n' '5f37d94b0c33a058fa5bbfa8e1aa5d92a8ce8036f466785df9767a47af8dbebf  candidate.uf2' | sha256sum -c -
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
printf '%s\n' "$predev" > "$dest/prior-pcm-address"
phase=verified-load-only-still-ROM
echo 'T060 VERIFIED_LOAD_ONLY: full 39,424 UF2 bytes verified; sectors 0–9; 1,536 extra programmed sector-tail zeros not verified; no reboot.'
touch "$dest/verify-pass"
