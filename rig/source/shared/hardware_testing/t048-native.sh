#!/bin/sh
# One T048 MEM-AP attach per PM #978; fixed reads only; no recovery.
set -eu
umask 077
export LC_ALL=C
H="$TINYRIG_SHARED/hardware_testing"
D="$H/T048-native"
prev="$H/T045-native"
mkdir "$D"
w="$(mktemp -d)"
exec 3>&1
phase=static-and-config-only
need_after=0
cleanup() {
  ret=$?
  trap - EXIT
  if [ "$need_after" -eq 1 ]; then
    python3 -I -B "$w/inventory.py" after >"$D/inventory-after.json" && arc=0 || arc=$?
    cat "$D/inventory-after.json"
    if [ "$arc" -ne 0 ]; then
      ret=1
    elif ! python3 -I -B - "$D" <<'PY'
import json,sys
from pathlib import Path
p=Path(sys.argv[1])
a,b=[json.loads((p/x).read_text()) for x in ("inventory-before.json","inventory-after.json")]
assert a["zero"]==b["zero"] and a["yd"]==b["yd"] and not (a["errors"] or b["errors"])
print("Post-attach passive tuple and Zero raw descriptor/instance match pre-attach")
PY
    then ret=1; fi
  fi
  printf "runner_exit=%s phase=%s utc_end=%s\n" "$ret" "$phase" "$(date -u +%FT%TZ)" >>"$D/runner.log"
  rm -rf "$w"
  cat "$D/runner.log" >&3
  exit "$ret"
}
trap cleanup EXIT
cd "$w"
exec >>"$D/runner.log" 2>&1
stop() { echo "T048 STOP: $*"; exit 1; }
echo "utc_start=$(date -u +%FT%TZ)"
echo 'PM #978; unchanged exclusive documented YD SWD topology GP2→SWCLK/GP3→SWDIO/common GND. No Cortex-M examine.'
echo 'Only SWD link/DP debug+system power and AP transport plus exact SRAM; core state is not measured. No restart/recovery.'
cp "$H/t048-memap.cfg" memap.cfg
cp "$H/t048-inventory.py" inventory.py
bin="$(command -v openocd)"
[ "$bin" = /usr/bin/openocd ] || stop 'unexpected tool executable'
sha256sum -c <<HASH
60f73fc60399cf9335c3ddf04ec8627493a6fa6baa5e6197900e596e7443057f  $bin
5ed9c067fe55b6c0ea04a8d9c1dd078a6afd4b8cafafcde39da211bcc175c657  /usr/share/openocd/scripts/interface/cmsis-dap.cfg
aad132008735bbafea3d18a304632c638f0fb99bfc19530c9f577eda2b10410a  /usr/share/openocd/scripts/target/swj-dp.tcl
9b42dab33a4cf41925a539ae6385debe07572266a59e81f5a0cd87a461a2dcd6  memap.cfg
0d490e30d78697de09d4c982b66352d367195cf28fe1ffbba0f4b21a973997e6  inventory.py
1378ae1efaafb555e0e0153f93e70d25c6c1e088d827fcd94591d80882b4b988  $prev/capture.jsonl
b6025db3b28c0e06506425feda30cf5ca5e5bc5ccab96f921ae8fdd9e7fe7916  $prev/runner.log
682036f6cfb63479b106d8e3ce8a1821a986a33f6c76d810d35c1be662c61ba2  $prev/node-watch.jsonl
HASH
sha256sum "$H/t048-native.sh"
grep -Fq 'old inode=1300832 Zero instance=158:458308 node=7:2425:bd:129' "$prev/runner.log" || stop 'T045 anchor missing'
python3 -I -B - "$prev" <<'PY'
from pathlib import Path
import json,sys
p=Path(sys.argv[1])
a,b=map(json.loads,(p/"capture.jsonl").read_text().splitlines())
assert a["plan"]["K"]=="CAF588A5312CB066"
assert b["snapshotsDecoded"][-1]["header"]["token"]==int(a["plan"]["K"],16)
assert b["cut"]["localSamples"][-1]["state"]=="absent"
w=[json.loads(i) for i in (p/"node-watch.jsonl").read_text().splitlines()]
assert next(x for x in w if x["kind"]=="identity-after")["snapshot"]["state"]=="absent"
print("T045 exact retained boot token/old absence receipt pinned")
PY
"$bin" -f memap.cfg -c t048_config_check -c shutdown >"$D/noinit.log" 2>&1 && nrc=0 || nrc=$?
cat "$D/noinit.log"
[ "$nrc" -eq 0 ] || stop 'config-only invocation failed'
grep -q '^Open On-Chip Debugger 0.12.0$' "$D/noinit.log" || stop 'wrong OpenOCD version'
grep -qx 'TARGET_NAMES=rp2040.sram' "$D/noinit.log" &&
  grep -qx 'TARGET_TYPE=mem_ap' "$D/noinit.log" &&
  grep -qx 'DAP_NAMES=rp2040.dap0' "$D/noinit.log" &&
  grep -q '^shutdown command invoked' "$D/noinit.log" || stop 'exact noinit config not observed'
if grep -Eiq '(^Error|examin|CMSIS-DAPv2|Interface Initialised)' "$D/noinit.log"; then stop 'unexpected noinit diagnostic or attach'; fi
phase=passive-identity-before
python3 -I -B inventory.py before >"$D/inventory-before.json" && irc=0 || irc=$?
cat "$D/inventory-before.json"
[ "$irc" -eq 0 ] || stop 'released absent-YD/exact-Zero precondition not met'
phase=one-mem-ap-session
need_after=1
"$bin" -f memap.cfg -c t048_capture_once -c shutdown >"$D/memap-read.log" 2>&1 && crc=0 || crc=$?
echo "OpenOCD mem_ap receipt exit=$crc"
cat "$D/memap-read.log"
[ "$crc" -eq 0 ] || stop 'MEM-AP command/identity failure; no retry'
grep -Fq 'serial=5044466888A8CC1C' "$D/memap-read.log" || stop 'exact probe not logged'
grep -Eq '^T048_BOUNDED_MATCH two_equal_non_atomic_samples=1 words_each=44 bytes_total=352 ' "$D/memap-read.log" || stop 'missing exact two stable word sets'
grep -q '^shutdown command invoked' "$D/memap-read.log" || stop 'missing clean shutdown'
if grep -Eiq '(^Error|Cortex-M|lockup|halted|unexpected)' "$D/memap-read.log"; then stop 'native diagnostic disqualifies receipt'; fi
phase=two-sram-samples-pending-passive-after
