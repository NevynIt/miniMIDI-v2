#!/bin/sh
# T049 PM #983: one normal return from T048's absent, no candidate action.
set -eu
umask 077
export LC_ALL=C
H="$TINYRIG_SHARED/hardware_testing"
D="$H/T049-native"
P="$H/T048-native"
mkdir "$D"
w="$(mktemp -d)"
exec 3>&1
phase=static-and-passive-guards
cleanup() {
  ret=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$ret" "$phase" "$(date -u +%FT%TZ)" >>"$D/recovery.log"
  rm -rf "$w"
  cat "$D/recovery.log" >&3
  exit "$ret"
}
trap cleanup EXIT
cd "$w"
exec >>"$D/recovery.log" 2>&1
stop() { echo "T049 STOP: $*"; exit 1; }
echo "utc_start=$(date -u +%FT%TZ)"
echo 'PM #983: one normal recovery only, exact T048 anchor on exclusive YD GP2→SWCLK/GP3→SWDIO/common GND. No flash, endpoint open, observer cycle or PCM action.'
B="$(command -v openocd)"
[ "$B" = /usr/bin/openocd ] || stop 'unexpected tool executable'
cp "$H/t048-inventory.py" inventory-before.py
cp "$H/t031-identity.py" identity.py
cp "$H/t031-linked-descriptors.hex" descriptors.hex
sha256sum -c <<HASH
60f73fc60399cf9335c3ddf04ec8627493a6fa6baa5e6197900e596e7443057f  $B
3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg
5ed9c067fe55b6c0ea04a8d9c1dd078a6afd4b8cafafcde39da211bcc175c657  /usr/share/openocd/scripts/interface/cmsis-dap.cfg
aad132008735bbafea3d18a304632c638f0fb99bfc19530c9f577eda2b10410a  /usr/share/openocd/scripts/target/swj-dp.tcl
0d490e30d78697de09d4c982b66352d367195cf28fe1ffbba0f4b21a973997e6  inventory-before.py
7cb13fa4cd7362c1184911b47f17cabef9074b5db3f31dbde4b2db041a60c3e6  identity.py
43838a3564ffc3317c07c9620c27e699860c8b13de446fe512e09fecc0a2c9fb  descriptors.hex
dd30d2f6ec4cd2455d30058cffc7f570f0d5301aa413b6fa2313ad8c8b4dd7a0  $P/inventory-after.json
c26308dbb8986687a63d7362f1aa44bcdf49eeeebcea1943b2abfb7695927eed  $P/memap-read.log
8ae47e245c13d9654ac8ecb312c254076086048f3dbedf2dbb67658d39d84b4c  $P/runner-status.txt
1378ae1efaafb555e0e0153f93e70d25c6c1e088d827fcd94591d80882b4b988  $H/T045-native/capture.jsonl
HASH
sha256sum "$H/t049-native.sh"
grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$P/runner-status.txt" || stop 'T048 runner not clean'
grep -Eq '^T048_BOUNDED_MATCH two_equal_non_atomic_samples=1 words_each=44 bytes_total=352 ' "$P/memap-read.log" || stop 'missing preserved T048 fixed read'
for n in 1 2; do
  grep -Eq "^T048_WORDS $n 0x20002a34 1 .* 0x20001110$" "$P/memap-read.log" || stop 'missing expected owner'
  grep -Eq "^T048_WORDS $n 0x200018a8 2 .* 0x312cb066 0xcaf588a5$" "$P/memap-read.log" || stop 'missing T045 token evidence'
done
python3 -I -B inventory-before.py before >"$D/inventory-before.json" && irc=0 || irc=$?
cat "$D/inventory-before.json"
[ "$irc" -eq 0 ] || stop 'absent 3-1/exact Zero precondition not met'
python3 -I -B - "$P/inventory-after.json" "$D/inventory-before.json" <<'PY'
import json,sys
from pathlib import Path
a,b=[json.loads(Path(i).read_text()) for i in sys.argv[1:]]
assert not (a["errors"] or b["errors"]) and a["zero"]==b["zero"] and a["yd"]==b["yd"]
print("Exact absent YD and same Zero raw descriptor/instance match the final T048 receipt")
PY
[ ! -e /sys/bus/usb/devices/3-1 ] && [ ! -L /sys/bus/usb/devices/3-1 ] || stop '3-1 changed at final reset guard'
[ "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)" = "158:458308" ] &&
  [ "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/042)" = "7:2425:bd:129" ] &&
  [ "$(cat /sys/bus/usb/devices/3-2/serial)" = "5044466888A8CC1C" ] || stop 'Zero changed at final reset guard'
phase=single-stock-reset-run
"$B" -c noinit -f /usr/share/openocd/scripts/interface/cmsis-dap.cfg -c 'adapter serial 5044466888A8CC1C' \
   -f /usr/share/openocd/scripts/target/rp2040.cfg -c 'adapter speed 1000' -c 'gdb_port disabled' \
   -c 'tcl_port disabled' -c 'telnet_port disabled' -c init -c 'reset run' -c shutdown \
   >"$D/openocd-reset-run.log" 2>&1 && rc=0 || rc=$?
echo "OpenOCD reset run exit=$rc"
cat "$D/openocd-reset-run.log"
[ "$rc" -eq 0 ] || stop 'normal reset failed'
grep -Fq 'serial=5044466888A8CC1C' "$D/openocd-reset-run.log" || stop 'missing adapter receipt'
grep -Fq 'shutdown command invoked' "$D/openocd-reset-run.log" || stop 'missing clean OpenOCD shutdown'
if grep -Eiq '(^Error|reset failed|unable|cannot)' "$D/openocd-reset-run.log"; then stop 'unexpected reset diagnostic'; fi
phase=fresh-YD-read-only-identity
python3 -I -B - "$D" <<'PY'
import hashlib,json,os,stat,sys,time
from pathlib import Path
p=Path(sys.argv[1]); u=Path("/sys/bus/usb/devices"); dev=u/"3-1"
first=json.loads((p/"inventory-before.json").read_text())["zero"]
keys=("busnum","devnum","idVendor","idProduct","serial","product","bConfigurationValue","dev")
def zero():
    z=(u/"3-2").resolve(strict=True); s=z.stat(); n=Path(first["char"]["path"]).lstat()
    data=(z/"descriptors").read_bytes()
    assert dict(path=str(z),rootDev=s.st_dev,rootInode=s.st_ino,
             fields={k:(z/k).read_text().rstrip("\n") for k in first["fields"]},
             char=dict(path=first["char"]["path"],dev=n.st_dev,inode=n.st_ino,isChar=stat.S_ISCHR(n.st_mode),
                       major=os.major(n.st_rdev),minor=os.minor(n.st_rdev)),
             descriptorHex=data.hex(),descriptorSHA256=hashlib.sha256(data).hexdigest())==first, "Zero changed after reset"
    return first
end=time.monotonic()+10
with (p/"enumeration-samples.jsonl").open("w") as f:
    while time.monotonic()<end:
        zero()
        try:
            q=dev.resolve(strict=True)
            ino=q.stat().st_ino
            a={k:(q/k).read_text().rstrip("\n") for k in keys}
            row=dict(us=time.monotonic_ns()//1000,ino=ino,path=str(q),**a)
            f.write(json.dumps(row)+"\n"); f.flush()
            assert a["busnum"]=="3" and (a["idVendor"],a["idProduct"])==("cafe","4009"),"wrong 3-1 occupant"
            if a["bConfigurationValue"]=="1":
                assert ino not in (1362802,1300832) and a["devnum"]!="62","not a fresh app instance"
                assert a["serial"]=="5044187858B16B0C" and a["product"]=="MiniMIDI V2 Reentry YD r2v1","wrong app"
                if all((q/f"3-1:1.{i}"/"interface").is_file() for i in (0,2)):
                    node=Path(f"/dev/bus/usb/003/{int(a['devnum']):03d}")
                    n=node.lstat()
                    assert stat.S_ISCHR(n.st_mode) and a["dev"]==f"{os.major(n.st_rdev)}:{os.minor(n.st_rdev)}","USB node not exact"
                    assert q.stat().st_ino==ino and (q/"devnum").read_text().strip()==a["devnum"]
                    row["usbfsChar"]=dict(path=str(node),device=n.st_dev,inode=n.st_ino,major=os.major(n.st_rdev),minor=os.minor(n.st_rdev))
                    (p/"fresh-generation-system.json").write_text(json.dumps(row)+"\n")
                    (p/"probe-after.json").write_text(json.dumps(dict(us=time.monotonic_ns()//1000,zero=zero()))+"\n")
                    break
        except FileNotFoundError:
            f.write(json.dumps(dict(us=time.monotonic_ns()//1000,state="absent-or-incomplete"))+"\n"); f.flush()
        time.sleep(.025)
    else:
        raise TimeoutError("no fresh exact same-port configured r2v1")
PY
newdev="$(python3 -I -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["devnum"])' "$D/fresh-generation-system.json")"
python3 -I -B identity.py r2-after "$newdev" descriptors.hex "$D"
cmp "$D/r2-after-descriptors.hex" "$H/T045-native/fresh/r2-after-descriptors.hex"
cmp "$D/r2-after-interface-0.txt" "$H/T045-native/fresh/r2-after-interface-0.txt"
cmp "$D/r2-after-interface-2.txt" "$H/T045-native/fresh/r2-after-interface-2.txt"
[ "$(cat /sys/bus/usb/devices/3-1/devnum)" = "$newdev" ] || stop 'fresh app changed after descriptor check'
[ "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)" = "158:458308" ] || stop 'probe changed after descriptor check'
phase=fresh-exact-r2v1-no-traffic
echo "Exact already-installed r2v1 returned at 3-1 003:$newdev; Zero unchanged. Recovery only."
