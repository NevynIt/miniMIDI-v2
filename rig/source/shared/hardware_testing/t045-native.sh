#!/bin/sh
# T045 / PM #896. One no-write normal reset, then one exact T043 native acquisition.
set -eu
umask 077
export LC_ALL=C
H="$TINYRIG_SHARED/hardware_testing"
dest="$H/T045-native"
load="$H/T031-rom-load-native"
boot="$H/T031-boot-native"
old="$H/T032-traffic-native"
last="$H/T035-native"
mkdir "$dest"  # one-shot latch; never overwrite any receipt
mkdir "$dest/before" "$dest/fresh"
work="$(mktemp -d)"
exec 3>&1
phase=static-and-current-generation-guards
watchpid=
cleanup() {
  ret=$?
  trap - EXIT
  if [ -n "$watchpid" ]; then
    wait "$watchpid" && wrc=0 || wrc=$?
    printf 'observer_exit=%s (independent node-only, not a lifecycle gate)\n' "$wrc" >> "$dest/runner.log"
  fi
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$ret" "$phase" "$(date -u +%FT%TZ)" >> "$dest/runner.log"
  [ ! -f "$work/meta.json" ] || cp "$work/meta.json" "$dest/meta.json"
  rm -rf "$work"
  cat "$dest/runner.log" >&3
  exit "$ret"
}
trap cleanup EXIT
cd "$work"
exec >>"$dest/runner.log" 2>&1
stop() { echo "T045 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" "$(cat "$d/bConfigurationValue")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
echo "utc_start=$(date -u +%FT%TZ)"
echo 'T045 PM #896: exact installed T029 only, no load or halt/probe; one normal reset then one native attempt.'
echo 'T020 authoritative lifecycle remains null. Optional filesystem watcher is node events only.'
[ -f "$load/verify-pass" ] && [ -f "$boot/boot-identity-pass" ] || stop 'missing original T032 load/boot gates'
for p in "$load" "$boot" "$last"; do
  grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$p/runner-status.txt" || stop "incomplete accepted prior receipt: $p"
done
cp "$H/t043-collect.py" collector.py
cp "$H/t007-acquire.py" t007-helper.py
cp "$H/t031-identity.py" identity.py
cp "$H/t031-linked-descriptors.hex" descriptors.hex
cp "$H/t031-meta-template.json" template.json
cp "$TINYRIG_SHARED/architect/T023-release.json" release.json
cp "$TINYRIG_SHARED/architect/T023-oracle.json" oracle.json
cp "$TINYRIG_SHARED/architect/T042-release.json" amend-release.json
cp "$TINYRIG_SHARED/architect/T042-J2-v1.json" amend-oracle.json
cp "$TINYRIG_SHARED/architect/T042-J2-v1.md" amend-doc.md
cp "$TINYRIG_SHARED/builder/T029-5349e8089ef9-build-manifest.json" build-manifest.json
sha256sum -c <<HASH
d125ceb4f7e6cd299f3da0194deb32f9d94fb58cb46cc5fdf92e51d1b303bb0a  collector.py
05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9  t007-helper.py
7cb13fa4cd7362c1184911b47f17cabef9074b5db3f31dbde4b2db041a60c3e6  identity.py
43838a3564ffc3317c07c9620c27e699860c8b13de446fe512e09fecc0a2c9fb  descriptors.hex
c97f925bde4f233a47353a1f3609d37ac51eac8996e30d803613f63bc2941ff6  template.json
297487434b3a7eb04b846f478d45cd0a6c3ec17939ae490d5eb1053af37e36a8  release.json
d6916e08968164f248729c9ce1c3419f7f8b0d7d861779127de4826b26f95599  oracle.json
f146d71e7864fad09d0c2d35b23f704313651015bc513c88ee1f743fe6614f04  amend-release.json
92f28eec3146117bf6b3bc668eab7d3943cf955cc6a3653fd7b1e9fd96dcd46c  amend-oracle.json
638ba5b6a0eb73806d4345362d829071d8de0e9e41b7a81084b978242122624a  amend-doc.md
a72e62b67812a67468acd0cdcc56fdd015656fd868d28f4080d61c4d736205d2  build-manifest.json
3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg
dbdc544bc3c5ea0b1020f5a9f36bea03281734f78223aebee142c47a0015a4f5  $load/verified-load.log
02530de85d440107e44e25fe8476ac58c5605819ab991f6a948144dc1ecc745b  $load/picotool-load-raw.log
1b7a8d40cbd272c44844c1179db7be2c80aafb68687562715710de84edaa960f  $old/capture.jsonl
a7b165c39ff0040c1d2d322915062c6887a265b2bcf43779155b8755b843f222  $last/capture.jsonl
HASH
grep -q '^runner_exit=0 phase=verified-load-only-still-ROM ' "$load/verified-load.log" || stop 'missing successful load phase'
grep -q 'raw picotool gate passed: Loading 100%, Verifying 100%, final OK' "$load/verified-load.log" || stop 'missing original load verification'
sha256sum "$H/t045-native.sh"
before="$(ident 3-1)"; probe="$(ident 3-2)"
echo "before 3-1: $before"; echo "before 3-2: $probe"
[ "$before" = "3|61|1|cafe:4009|5044187858B16B0C|MiniMIDI V2 Reentry YD r2v1" ] || stop "not exact current T032/T035 boot"
[ "$probe" = "3|42|1|2e8a:000c|5044466888A8CC1C|Debugprobe on Pico (CMSIS-DAP)" ] || stop "Zero changed"
zero_instance="$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)"
zero_node="$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/042)"
python3 -I -B identity.py r2-after 61 descriptors.hex "$dest/before"
cmp "$dest/before/r2-after-identity.json" "$boot/r2-after-identity.json"
cmp "$dest/before/r2-after-descriptors.hex" "$boot/r2-after-descriptors.hex"
old_inode="$(stat -Lc '%i' /sys/bus/usb/devices/3-1)"
python3 -I -B - "$last/capture.jsonl" "$old_inode" <<'PYOLD'
import json,sys
from pathlib import Path
lines=[json.loads(i) for i in Path(sys.argv[1]).read_text().splitlines()]
r=next(x for x in lines if x["kind"]=="receipt")
p=Path("/sys/bus/usb/devices/3-1").resolve(strict=True)
assert r["before"]==r["after"] and r["after"]["sysfs"]["inode"]==int(sys.argv[2])
assert r["after"]["sysfs"]["devPath"]==str(p) and p.stat().st_ino==int(sys.argv[2])
print(f"Current YD still T035 parent instance {p} inode {p.stat().st_ino}")
PYOLD
# Opportunistic, bounded and never a prerequisite to the otherwise authorized transition.
if printf '%s\n' "fc012c6d9390117dfd3436d6875af4f73ac4a3b523fb377a59ca75d728c107a2  $H/t020-usbnode-watch.py" | sha256sum -c -; then
  { stat -f -c 'watch directory fstype=%T (%t)' /dev/bus/usb/003
    if [ -r /proc/self/mountinfo ]; then cat /proc/self/mountinfo; else echo 'mountinfo not exposed'; fi
  } >"$dest/node-source.txt" 2>&1 || :
  python3 -I -B "$H/t020-usbnode-watch.py" --seconds 12 >"$dest/node-watch.jsonl" 2>"$dest/node-watch.stderr" &
  watchpid=$!
fi
[ "$before" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop 'tuple changed before reset'
[ "$old_inode" = "$(stat -Lc '%i' /sys/bus/usb/devices/3-1)" ] || stop 'YD inode changed before reset'
[ "$zero_instance" = "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)" ] &&   [ "$zero_node" = "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/042)" ] || stop 'Zero instance changed before reset'
echo "pre-reset utc=$(date -u +%FT%TZ), old inode=$old_inode Zero instance=$zero_instance node=$zero_node"
phase=single-serial-bound-reset-run
openocd -c noinit -f interface/cmsis-dap.cfg -c 'adapter serial 5044466888A8CC1C' \
   -f target/rp2040.cfg -c 'adapter speed 1000' -c 'gdb_port disabled' \
   -c 'tcl_port disabled' -c 'telnet_port disabled' -c init -c 'reset run' -c shutdown \
   >"$dest/openocd-reset-run.log" 2>&1 && rc=0 || rc=$?
echo "OpenOCD reset run exit=$rc"
cat "$dest/openocd-reset-run.log"
[ "$rc" -eq 0 ] || stop 'reset failed'
grep -Fq 'serial=5044466888A8CC1C' "$dest/openocd-reset-run.log" || stop 'missing selected adapter receipt'
grep -Fq 'shutdown command invoked' "$dest/openocd-reset-run.log" || stop 'missing clean OpenOCD shutdown'
if grep -Eiq '(^Error|reset failed|unable|cannot)' "$dest/openocd-reset-run.log"; then stop 'unexpected reset diagnostic'; fi
phase=fresh-YD-binary-identity-and-binding
python3 -I -B - "$dest" "$old_inode" <<'PYBOOT'
import sys,time,json,stat,os,runpy
from pathlib import Path
d=Path(sys.argv[1]); oldino=int(sys.argv[2])
p=Path("/sys/bus/usb/devices/3-1")
deadline=time.monotonic()+10
with (d/"readdress-samples.jsonl").open("w") as f:
    while time.monotonic()<deadline:
        try:
            q=p.resolve(strict=True)
            a={k:(q/k).read_text().strip() for k in ("busnum","devnum","idVendor","idProduct","serial","product","bConfigurationValue")}
            row=dict(us=time.monotonic_ns()//1000,ino=q.stat().st_ino,path=str(q),**a)
            f.write(json.dumps(row)+"\n");f.flush()
            assert a["busnum"]=="3" and (a["idVendor"],a["idProduct"])==("cafe","4009"),"unexpected same-port occupant"
            if a["bConfigurationValue"]=="1" and a["devnum"]!="61":
                assert row["ino"]!=oldino,"address differs but prior parent inode persists"
                assert a["serial"]=="5044187858B16B0C" and a["product"]=="MiniMIDI V2 Reentry YD r2v1","wrong fresh app"
                if all((q/f"3-1:1.{i}"/"interface").is_file() for i in (0,2)):
                    (d/"fresh-generation-system.json").write_text(json.dumps(row)+"\n")
                    break
        except FileNotFoundError:
            f.write(json.dumps(dict(us=time.monotonic_ns()//1000,state="absent-or-incomplete"))+"\n");f.flush()
        time.sleep(.025)
    else:
        raise TimeoutError("no fresh exact same-port configured candidate")
PYBOOT
newdev="$(python3 -I -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["devnum"])' "$dest/fresh-generation-system.json")"
python3 -I -B identity.py r2-after "$newdev" descriptors.hex "$dest/fresh"
cmp "$dest/fresh/r2-after-descriptors.hex" "$boot/r2-after-descriptors.hex"
fresh="$(ident 3-1)"; echo "fresh 3-1: $fresh"
[ "$fresh" = "3|$newdev|1|cafe:4009|5044187858B16B0C|MiniMIDI V2 Reentry YD r2v1" ] || stop 'new tuple changed'
[ "$probe" = "$(ident 3-2)" ] && [ "$zero_instance" = "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)" ] &&   [ "$zero_node" = "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/042)" ] || stop 'Zero changed after reset'
python3 -I -B - "$dest" <<'PYMETA'
import json,sys,time,runpy
from pathlib import Path
d=Path(sys.argv[1])
meta=json.loads(Path("template.json").read_text())
obs=json.loads((d/"fresh/r2-after-identity.json").read_text())
sysobs=json.loads((d/"fresh-generation-system.json").read_text())
assert obs["descriptorSHA256"]==meta["candidate"]["descriptorSHA256"]
root=Path("/sys/bus/usb/devices/3-1").resolve(strict=True)
assert str(root)==sysobs["path"] and root.stat().st_ino==sysobs["ino"]
meta["generation"]=obs["usb"]
meta["refs"]["buildLoad"]+="; unchanged installed image from T032/T035; T045-native/{before,fresh,openocd-reset-run.log}"
meta["refs"]["oracle"]+=" + architect/{T042-release.json,T042-J2-v1.json,T042-J2-v1.md}"
assert all(meta["refs"][k] is None for k in ("loadLifecycleControl","hostEvents","hostCoverage"))
snapshot=runpy.run_path("t007-helper.py")["snapshot"](meta)
assert snapshot["descriptorHex"]==Path("descriptors.hex").read_text().strip()
assert root.stat().st_ino==sysobs["ino"]
(d/"pre-open-binding-snapshot.json").write_text(json.dumps(snapshot,indent=2)+"\n")
Path("meta.json").write_text(json.dumps(meta,indent=2)+"\n")
print("Read-only first epoch bindings:",snapshot["streams"])
PYMETA
[ "$fresh" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop 'tuple changed before the one collector'
phase=first-and-only-T043-capture
python3 -I -B -u collector.py --native-authorized --release release.json --oracle oracle.json \
  --amend-release amend-release.json --amend-json amend-oracle.json --amend-doc amend-doc.md \
  --meta meta.json --t007-helper t007-helper.py >"$dest/capture.jsonl" 2>"$dest/capture.stderr" && crc=0 || crc=$?
echo "T043 collector exit=$crc"
python3 -I -B - "$dest/capture.jsonl" "$old/capture.jsonl" "$last/capture.jsonl" <<'PYOUT'
import pathlib,sys,json
def rec(f): return [json.loads(x) for x in pathlib.Path(f).read_text().splitlines()]
a,b,c=[rec(f) for f in sys.argv[1:]]
plan=next(x["plan"] for x in a if x["kind"]=="plan")
prior=next(x["plan"] for x in b if x["kind"]=="plan")
tag=next(x["tag"] for x in c if x["kind"]=="plan")
assert plan["K"]!=prior["K"] and not (set(plan["tags"]+plan["j2Ready"]["extraTags"]) & set(prior["tags"]+[tag]))
assert plan["bounds"]["quietUs"]==250000 and plan["bounds"]["responseUs"]==2000000
r=next(x for x in a if x["kind"]=="receipt")
print("T043 completeTrafficLocal:",r["completeTrafficLocal"],"raw rows:",len(r["io"]),"frames:",len(r["frames"]))
print("J2 readiness:",r["j2Ready"])
print("Accepted snapshots:",[s["stage"] for s in r["snapshotsDecoded"]])
print("Errors:",r["errors"],"residual rows:",len(r["residual"]))
print("Marker:",r["cut"].get("markerFrame"),"epochs:",[(e["epoch"],e["generation"]["address"]) for e in r["epochs"]])
print("Local monitor/lifecycle:",r["lifecycle"])
PYOUT
exit "$crc"
