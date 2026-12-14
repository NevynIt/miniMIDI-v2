#!/bin/sh
# T061 PM #1167 one MEM-AP-only read on exact checked T060 post-cut generation.
set -eu
umask 077
export LC_ALL=C
H="$TINYRIG_SHARED/hardware_testing"; B="$TINYRIG_SHARED/builder"; P="$H/T060-capture-native"
D="$H/T061-native"
mkdir "$D"
w="$(mktemp -d)"
exec 3>&1
phase=static-and-passive-guards
after=0
inventory() {
 python3 -I -B inventory.py "$1" "$P/capture.jsonl" "$H/T060-ROM-check-native/current.jsonl" current-guard.py linked-descriptors.bin "$D/inventory-$1.json"
}
cleanup() {
  ret=$?
  trap - EXIT
  if [ "$after" -eq 1 ]; then
    inventory after >"$D/inventory-after-raw.log" 2>&1 && arc=0 || arc=$?
    cat "$D/inventory-after-raw.log"
    if [ "$arc" -ne 0 ]; then
      ret=1
    elif ! python3 -I -B - "$D" <<'PY'
import json,sys
from pathlib import Path
d=Path(sys.argv[1])
a,b=[json.loads((d/i).read_text()) for i in ("inventory-before.json","inventory-after.json")]
assert all(a[i]==b[i] for i in ("yd","zero","strings"))
print("Final passive exact post-cut YD/Zero/strings match before")
PY
    then ret=1; fi
  fi
  printf "runner_exit=%s phase=%s utc_end=%s\n" "$ret" "$phase" "$(date -u +%FT%TZ)" >>"$D/runner.log"
  rm -rf "$w"
  tail -n 55 "$D/runner.log" >&3
  exit "$ret"
}
trap cleanup EXIT
cd "$w"
exec >>"$D/runner.log" 2>&1
stop() { echo "T061 STOP: $*"; exit 1; }
echo "utc_start=$(date -u +%FT%TZ)"
echo 'PM #1167 scope: one exact post-cut SRAM MEM-AP session, only DP/AP transport; no CPU/PPB or peripheral reads, app FD, reset or writes.'
[ "$(command -v openocd)" = /usr/bin/openocd ] || stop 'wrong tool path'
cp "$H/t061-memap.cfg" memap.cfg
cp "$H/t061-inventory.py" inventory.py
cp "$H/t061-decode.py" decode.py
cp "$H/t060-current-rom.py" current-guard.py
cp "$B/T057-907b644dc8dd-restore-ram-layout.json" layout.json
cp "$B/T057-907b644dc8dd-build-manifest.json" build-manifest.json
base64 -d "$B/T057-907b644dc8dd-usb-descriptors.b64" > linked-descriptors.bin
sha256sum -c <<HASH
60f73fc60399cf9335c3ddf04ec8627493a6fa6baa5e6197900e596e7443057f  /usr/bin/openocd
5ed9c067fe55b6c0ea04a8d9c1dd078a6afd4b8cafafcde39da211bcc175c657  /usr/share/openocd/scripts/interface/cmsis-dap.cfg
aad132008735bbafea3d18a304632c638f0fb99bfc19530c9f577eda2b10410a  /usr/share/openocd/scripts/target/swj-dp.tcl
edcb374c147b5b1db1aa11d71e7e617626282b0d16b7f3df686c52b7113e0fd2  memap.cfg
c3ec43e0fcbe614da223f01860968cb215bff7164d5cd6ee93eff9e11dbbdf05  inventory.py
a39b46e592fe5d29b345a5eb9d86c4a8507c911422316a8e265abcdc133f5d93  decode.py
4b46d54468f9dc9a281003311784f022561fe273e0cfa087d267de22b81b2ed5  current-guard.py
f8493dc5f9396496306347230fcdc21fe330dc2d04cd99e12b82125337ce1fd8  layout.json
e2c0c342a00aa51c13644b55f1eaa7af6398b95abcf9c684ec0d0c87e64e2e72  build-manifest.json
83a5b9990d28bdf526187de642b5b50591378deae03ebd9c2e96bc50ffb95dfb  linked-descriptors.bin
20b5fea862d4ffad465b16df72c0ac3998cc8897e459c305c0415e09e72c29a6  $P/capture.jsonl
a465ae22a952f5a1e0234f277f43a212253ff48d568b5cc62510aac49f3ea222  $P/runner-status.txt
724c60df8efa50207acf0f6ef17157064f48a756952e8698b1fd61d1fdbde982  $P/boot-capture.log
4b44dfb166ca1815357353e885e0fce93843f9312f6ee8c33f85481ecf754f59  $H/T060-ROM-check-native/current.jsonl
HASH
sha256sum "$H/t061-native.sh"
grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$P/runner-status.txt" || stop 'original liveness runner not clean'
python3 -I -B - "$P/capture.jsonl" layout.json build-manifest.json <<'PY'
from pathlib import Path
import json,sys
a,r=map(json.loads,Path(sys.argv[1]).read_text().splitlines())
assert a["plan"]["K"]=="7636D197C1496239"
assert all(x["header"]["token"]==int(a["plan"]["K"],16) for x in r["snapshotsDecoded"][1:])
m,b=[json.loads(Path(p).read_text()) for p in sys.argv[2:]]
assert m["owner"]==dict(slotAddress="0x20002b1c",bytes=4,expectedPointee="0x20001110")
assert m["controller"]["address"]=="0x20001990" and m["restore"]["address"]=="0x200018a8" and m["restore"]["alignedWindowWords"]==58
assert (m["restore"]["fields"]["magic"]["offset"],m["restore"]["fields"]["version"]["offset"])==(112,116)
assert a["plan"]["candidate"]["uf2Sha256"]==b["uf2SHA256"]
print("Current T057 layout, exact T060 old K and full cut receipt pinned")
PY
/usr/bin/openocd -f memap.cfg -c t061_config_check -c shutdown >"$D/noinit.log" 2>&1 && nrc=0 || nrc=$?
cat "$D/noinit.log"
[ "$nrc" -eq 0 ] || stop 'config-only openocd invocation failed'
grep -q '^Open On-Chip Debugger 0.12.0$' "$D/noinit.log"
grep -qx 'TARGET_NAMES=rp2040.sram' "$D/noinit.log"
grep -qx 'TARGET_TYPE=mem_ap' "$D/noinit.log"
grep -qx 'DAP_NAMES=rp2040.dap0' "$D/noinit.log"
grep -q '^shutdown command invoked' "$D/noinit.log"
if grep -Eiq '(^Error|examin|CMSIS-DAPv2|Interface Initialised)' "$D/noinit.log"; then stop 'unexpected config-only diagnostic or attach'; fi
inventory before >"$D/inventory-before-raw.log" 2>&1 && irc=0 || irc=$?
cat "$D/inventory-before-raw.log"
[ "$irc" -eq 0 ] || stop 'exact current YD/Zero precondition not met'
python3 -I -B - "$D/inventory-before.json" <<'PY'
from pathlib import Path
import json,sys,hashlib
x=bytes.fromhex(json.loads(Path(sys.argv[1]).read_text())["zero"]["descriptorHex"])
assert hashlib.sha256(x).hexdigest()=="f695477c44bb7eaf18a11dfd097f7b3362ad04372fe93ac6f08a9f89d2f94e6a"
Path("zero-descriptors.bin").write_bytes(x)
PY
phase=one-exact-mem-ap-session
after=1
/usr/bin/openocd -f memap.cfg -c t061_capture_once -c shutdown >"$D/memap-read.log" 2>&1 && crc=0 || crc=$?
echo "OpenOCD mem_ap receipt exit=$crc"
cat "$D/memap-read.log"
[ "$crc" -eq 0 ] || stop 'MEM-AP read guard or data failure; no retry'
grep -Fq 'serial=5044466888A8CC1C' "$D/memap-read.log"
grep -Eq '^T061_BOUNDED_MATCH two_equal_non_atomic_samples=1 words_each=61 bytes_total=488 ' "$D/memap-read.log"
grep -q '^shutdown command invoked' "$D/memap-read.log"
if grep -Eiq '(^Error|Cortex-M|lockup|halted|unexpected)' "$D/memap-read.log"; then stop 'native diagnostic disqualifies receipt'; fi
phase=raw-rsr1-held-pending-final-passive-check
python3 -I -B decode.py "$D/memap-read.log" layout.json >"$D/decoded.json"
