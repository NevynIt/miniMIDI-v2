#!/bin/sh
# T060 PM #1155: continuation exactly at held ROM writer. No entry, idle request or reboot.
set -eu
umask 077
export LC_ALL=C
H="$TINYRIG_SHARED/hardware_testing"; B="$TINYRIG_SHARED/builder"; P="$H/T060-ROM-check-native"
D="$H/T060-writer-native"
mkdir "$D"
w="$(mktemp -d)"
exec 3>&1
phase=verify-exact-held-ROM-writer-input
cleanup() {
  ret=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$ret" "$phase" "$(date -u +%FT%TZ)" >>"$D/verified-load.log"
  rm -rf "$w"
  tail -n 50 "$D/verified-load.log" >&3
  exit "$ret"
}
trap cleanup EXIT
cd "$w"
exec >>"$D/verified-load.log" 2>&1
stop() { echo "T060 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
echo "utc_start=$(date -u +%FT%TZ)"
echo 'T060 PM #1155 continuation only: no helper, repeat idle, SWD or automatic app boot.'
sha256sum "$H/t060-writer-only.sh"
grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$P/runner-status.txt" || stop 'original read-only gate not clean'
[ ! -e "$H/T060-load-native/verify-pass" ] && [ ! -e "$H/T060-load-native/picotool-load-raw.log" ] || stop 'prior writer unexpectedly present'
base64 -d "$B/T057-907b644dc8dd.uf2.b64" > candidate.uf2
base64 -d "$B/T057-907b644dc8dd-usb-descriptors.b64" > linked-descriptors.bin
cp "$B/T057-907b644dc8dd-build-manifest.json" build-manifest.json
cp "$B/T057-907b644dc8dd-restore-ram-layout.json" restore-layout.json
cp "$H/t058-audit.py" .
cp "$H/t060-current-rom.py" current-guard.py
cp "$H/t017-rom-guard.py" rom-guard.py
cp "$H/t013-check-load.py" load-check.py
sha256sum -c <<HASH
5f37d94b0c33a058fa5bbfa8e1aa5d92a8ce8036f466785df9767a47af8dbebf  candidate.uf2
e2c0c342a00aa51c13644b55f1eaa7af6398b95abcf9c684ec0d0c87e64e2e72  build-manifest.json
83a5b9990d28bdf526187de642b5b50591378deae03ebd9c2e96bc50ffb95dfb  linked-descriptors.bin
f8493dc5f9396496306347230fcdc21fe330dc2d04cd99e12b82125337ce1fd8  restore-layout.json
d0de55f3070bf33d0a1ed48614a142284a5895061c4a93779f34f662042c47a8  t058-audit.py
4b46d54468f9dc9a281003311784f022561fe273e0cfa087d267de22b81b2ed5  current-guard.py
d09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  rom-guard.py
597997305d5b7b786a37a10acd18d9c95a8b492e85d6499e6d58c471b9dd4ff5  load-check.py
4b44dfb166ca1815357353e885e0fce93843f9312f6ee8c33f85481ecf754f59  $P/current.jsonl
70d7c44aa370c1f70fde432911f73ccd958989b75d94392f9cdcc86acafb420b  $P/rom-idle.json
4fb9bf4b46a4a508bd3d4e56f05b52eb5ba100188cb157dadf5d40e718d6f1ed  $H/T060-load-native/verified-load.log
425548f73fe6ad1e59bc79a145572adbe073dd2e3f8993dfffddf0f48180ff66  $H/t060-boot-after-writer.sh
HASH
python3 -I -B t058-audit.py candidate.uf2 build-manifest.json linked-descriptors.bin restore-layout.json >"$D/artifact-audit.txt"
cat "$D/artifact-audit.txt"
pv="$(picotool version)"
echo "$pv"
case "$pv" in 'picotool v2.2.0 '*) ;; *) stop 'wrong picotool version';; esac
capture() {
  python3 -I -B - "$P" "$D" "$1" <<'PY'
from pathlib import Path
import json,sys,runpy
p,d=map(Path,sys.argv[1:3])
prior=[json.loads(i) for i in (p/"current.jsonl").read_text().splitlines()]
a0,a1,a2=[next(x for x in prior if x["kind"]==k) for k in ("before","pre-status","after")]
assert all(a0["yd"]==x["yd"] and a0["zero"]==x["zero"] for x in (a1,a2))
r=next(x for x in prior if x["kind"]=="receipt")
idle=(p/"rom-idle.json").read_bytes()
raw=next(x for x in prior if x["kind"]=="one-status")
assert r["observedFreshIdle"] and r["statusAttempted"] and not r["errors"]
assert raw["setupHex"]=="c142000000001000" and raw["rc"]==0 and bytes.fromhex(raw["stdoutHex"])==idle and not raw["stderrHex"]
assert json.loads(idle)==dict(result="fresh_idle",port="3-1",bus=3,address=66,serial="E0C9125B0D9B",interface=0,
                              token=0,status=0,command=0,in_progress=0,status_hex="00"*16)
m=runpy.run_path("current-guard.py")
z,y=(m["snapshot"](q) for q in ("3-2","3-1"))
(d/(sys.argv[3]+".json")).write_text(json.dumps(dict(zero=z,yd=y))+"\n")
assert z==a2["zero"] and y==a2["yd"],"held exact ROM/Zero differs from the original idle checkpoint"
assert (y["fields"]["devnum"],y["inode"],y["nodeInode"],y["nodeRdev"])==("66",1405205,2917,"189:321")
print("Current passive full ROM/Zero tuple equals original fresh-idle generation",sys.argv[3])
PY
}
capture before-writer
python3 -I -B rom-guard.py 65 >"$D/rom-before-writer.json"
cp rom-descriptors.hex "$D/rom-before-writer-descriptors.hex"
read -r romdev serial iface < rom-args.txt
[ "$romdev" = 66 ] && [ "$serial" = E0C9125B0D9B ] && [ "$iface" = 0 ] || stop 'wrong held PICOBOOT tuple'
capture immediate-pre-writer
phase=one-stock-verify-load
echo 'One stock picotool load -v candidate.uf2 --bus 3 --address 66 --vid 0x2e8a'
picotool load -v candidate.uf2 --bus 3 --address 66 --vid 0x2e8a >"$D/picotool-load-raw.log" 2>&1 && wrc=0 || wrc=$?
echo "picotool load -v exit=$wrc"
wc -c "$D/picotool-load-raw.log"
[ "$wrc" -eq 0 ] || stop 'stock writer failed, no retry/boot'
python3 -I -B load-check.py "$D/picotool-load-raw.log"
python3 -I -B - "$D/picotool-load-raw.log" <<'PY'
import re,sys
from pathlib import Path
raw=Path(sys.argv[1]).read_bytes().decode("utf8","strict")
lines=[x.strip() for x in raw.replace("\r","\n").splitlines() if x.strip()]
assert lines[-1]=="OK" and all(re.fullmatch(r"(?:Loading into Flash|Verifying Flash):[ ]*\[[= ]+\][ ]*[0-9]{1,3}%",x)
                                for x in lines[:-1]), "unexpected native writer stdout/stderr diagnostic"
print(f"Entire raw writer log reviewed: {len(lines)-1} progress lines, final OK, no other output")
PY
capture after-writer
python3 -I -B rom-guard.py 65 >"$D/post-load-rom-tuple.json"
cmp "$D/rom-before-writer.json" "$D/post-load-rom-tuple.json"
cmp rom-descriptors.hex "$D/rom-before-writer-descriptors.hex"
cp rom-descriptors.hex "$D/rom-descriptors.hex"
cat "$D/post-load-rom-tuple.json"
{
 stat -Lc '%d:%i' /sys/bus/usb/devices/3-1
 stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/066
} >"$D/exact-post-load-rom-instance"
[ "$(sed -n '1p' "$D/exact-post-load-rom-instance")" = '158:1405205' ] &&
  [ "$(sed -n '2p' "$D/exact-post-load-rom-instance")" = '7:2917:bd:141' ] || stop 'ROM changed after writer'
[ "$(ident 3-1)" = '3|66|2e8a:0003|E0C9125B0D9B|RP2 Boot' ] &&
  [ "$(ident 3-2)" = '3|42|2e8a:000c|5044466888A8CC1C|Debugprobe on Pico (CMSIS-DAP)' ] || stop 'tuple changed after verified writer'
ident 3-1 >"$D/exact-post-load-rom"
ident 3-2 >"$D/exact-zero"
phase=verified-load-only-still-ROM
echo 'T060 VERIFIED_LOAD_ONLY: full 39,424 UF2 bytes verified; sectors 0–9; 1,536 extra programmed sector-tail zeros not verified; no reboot.'
touch "$D/verify-pass"
