#!/bin/sh
# T060 PM #1155: conditional boot after held-ROM writer continuation, then one T058 native observation.
set -eu
umask 077
export LC_ALL=C
H="$TINYRIG_SHARED/hardware_testing"; A="$TINYRIG_SHARED/architect"; B="$TINYRIG_SHARED/builder"
L="$H/T060-writer-native"; D="$H/T060-capture-native"
mkdir "$D"
w="$(mktemp -d)"
exec 3>&1
phase=approved-load-recheck-before-single-boot
cleanup() {
  ret=$?
  trap - EXIT
  [ ! -f "$w/meta.json" ] || cp "$w/meta.json" "$D/meta.json"
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$ret" "$phase" "$(date -u +%FT%TZ)" >>"$D/boot-capture.log"
  rm -rf "$w"
  tail -n 53 "$D/boot-capture.log" >&3
  exit "$ret"
}
trap cleanup EXIT
cd "$w"
exec >>"$D/boot-capture.log" 2>&1
stop() { echo "T060 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
echo "utc_start=$(date -u +%FT%TZ)"
echo 'T060 conditional exact r2v2 boot and one liveness-only T058. No fresh FD or app command after marker; no RSR1, retry, rollback or extra cycle.'
[ -f "$L/verify-pass" ] || stop 'missing exact verified-load gate'
grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$L/runner-status.txt" || stop 'load phase runner failure'
grep -q '^runner_exit=0 phase=verified-load-only-still-ROM ' "$L/verified-load.log" || stop 'wrong load phase'
grep -Eq '^Entire raw writer log reviewed: [0-9]+ progress lines, final OK, no other output$' "$L/verified-load.log" || stop 'missing clean combined writer review'
grep -Fq 'T060 VERIFIED_LOAD_ONLY: full 39,424 UF2 bytes verified; sectors 0–9; 1,536 extra programmed sector-tail zeros not verified; no reboot.' "$L/verified-load.log" || stop 'wrong verify bounds'
printf '%s\n' "$1  $L/verified-load.log" "$2  $L/picotool-load-raw.log" "$3  $L/post-load-rom-tuple.json" | sha256sum -c -
[ "$(command -v openocd)" = /usr/bin/openocd ] || stop 'wrong executable'
cp "$H/t017-rom-guard.py" rom-guard.py
cp "$H/t058-liveness.py" collector.py
cp "$H/t043-collect.py" base.py
cp "$H/t007-acquire.py" t007-helper.py
cp "$B/T057-907b644dc8dd-build-manifest.json" build-manifest.json
base64 -d "$B/T057-907b644dc8dd-usb-descriptors.b64" > linked-descriptors.bin
cp "$A/T023-release.json" release.json
cp "$A/T023-oracle.json" oracle.json
cp "$A/T042-release.json" amend-release.json
cp "$A/T042-J2-v1.json" amend-oracle.json
cp "$A/T042-J2-v1.md" amend-doc.md
sha256sum -c <<'HASH'
60f73fc60399cf9335c3ddf04ec8627493a6fa6baa5e6197900e596e7443057f  /usr/bin/openocd
3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg
5ed9c067fe55b6c0ea04a8d9c1dd078a6afd4b8cafafcde39da211bcc175c657  /usr/share/openocd/scripts/interface/cmsis-dap.cfg
aad132008735bbafea3d18a304632c638f0fb99bfc19530c9f577eda2b10410a  /usr/share/openocd/scripts/target/swj-dp.tcl
d09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  rom-guard.py
010633e2800aca52b7bc895b15ee569e8d9db43554ff3c7f08ee46012179bfd6  collector.py
d125ceb4f7e6cd299f3da0194deb32f9d94fb58cb46cc5fdf92e51d1b303bb0a  base.py
05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9  t007-helper.py
e2c0c342a00aa51c13644b55f1eaa7af6398b95abcf9c684ec0d0c87e64e2e72  build-manifest.json
83a5b9990d28bdf526187de642b5b50591378deae03ebd9c2e96bc50ffb95dfb  linked-descriptors.bin
297487434b3a7eb04b846f478d45cd0a6c3ec17939ae490d5eb1053af37e36a8  release.json
d6916e08968164f248729c9ce1c3419f7f8b0d7d861779127de4826b26f95599  oracle.json
f146d71e7864fad09d0c2d35b23f704313651015bc513c88ee1f743fe6614f04  amend-release.json
92f28eec3146117bf6b3bc668eab7d3943cf955cc6a3653fd7b1e9fd96dcd46c  amend-oracle.json
638ba5b6a0eb73806d4345362d829071d8de0e9e41b7a81084b978242122624a  amend-doc.md
HASH
sha256sum "$H/t060-boot-after-writer.sh"
rom="$(ident 3-1)"; probe="$(ident 3-2)"
echo "held ROM 3-1: $rom"; echo "Zero 3-2: $probe"
[ "$rom" = "$(cat "$L/exact-post-load-rom")" ] || stop 'not held ROM tuple'
[ "$probe" = '3|42|2e8a:000c|5044466888A8CC1C|Debugprobe on Pico (CMSIS-DAP)' ] &&
  [ "$probe" = "$(cat "$L/exact-zero")" ] || stop 'wrong Zero'
python3 -I -B rom-guard.py 65 >"$D/rom-before-reset.json"
cmp "$D/rom-before-reset.json" "$L/post-load-rom-tuple.json"
cp rom-descriptors.hex "$D/rom-descriptors.hex"
cmp "$D/rom-descriptors.hex" "$L/rom-descriptors.hex"
read -r romdev serial iface < rom-args.txt
[ "$serial" = E0C9125B0D9B ] && [ "$iface" = 0 ] || stop 'bad exact ROM precondition'
rom_node="$(printf '/dev/bus/usb/003/%03d' "$romdev")"
{
 stat -Lc '%d:%i' /sys/bus/usb/devices/3-1
 stat -Lc '%d:%i:%t:%T' "$rom_node"
} >"$D/rom-instance.txt"
cmp "$D/rom-instance.txt" "$L/exact-post-load-rom-instance"
zero_ok() {
  [ "$probe" = "$(ident 3-2)" ] &&
  [ "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)" = '158:458308' ] &&
  [ "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/042)" = '7:2425:bd:129' ]
}
[ "$rom" = "$(ident 3-1)" ] && zero_ok || stop 'tuple changed before reset'
phase=separate-single-stock-reset-run
/usr/bin/openocd -c noinit -f /usr/share/openocd/scripts/interface/cmsis-dap.cfg -c 'adapter serial 5044466888A8CC1C' \
   -f /usr/share/openocd/scripts/target/rp2040.cfg -c 'adapter speed 1000' -c 'gdb_port disabled' \
   -c 'tcl_port disabled' -c 'telnet_port disabled' -c init -c 'reset run' -c shutdown \
   >"$D/openocd-reset-run.log" 2>&1 && rc=0 || rc=$?
echo "OpenOCD reset run exit=$rc"
cat "$D/openocd-reset-run.log"
[ "$rc" -eq 0 ] || stop 'normal reset failed'
grep -Fq 'serial=5044466888A8CC1C' "$D/openocd-reset-run.log" || stop 'missing selected adapter'
grep -q '^shutdown command invoked' "$D/openocd-reset-run.log" || stop 'missing shutdown'
if grep -Eiq '(^Error|reset failed|unable|cannot)' "$D/openocd-reset-run.log"; then stop 'unexpected reset diagnostic'; fi
phase=fresh-r2v2-passive-identity
python3 -I -B - "$D" "$romdev" <<'PY'
import os,hashlib,json,sys,stat,time,runpy
from pathlib import Path
p=Path(sys.argv[1]); rom=sys.argv[2]; port=Path("/sys/bus/usb/devices/3-1")
want=Path("linked-descriptors.bin").read_bytes()
v=runpy.run_path("collector.py")
fields=("busnum","devnum","idVendor","idProduct","serial","product","bConfigurationValue","dev","speed")
end=time.monotonic()+10
with (p/"enumeration-samples.jsonl").open("w") as f:
    while time.monotonic()<end:
        try:
            q=port.resolve(strict=True); s=q.stat()
            a={k:(q/k).read_text().rstrip("\n") for k in fields}
            row=dict(us=time.monotonic_ns()//1000,ino=s.st_ino,path=str(q),**a)
            f.write(json.dumps(row)+"\n"); f.flush()
            assert a["busnum"]=="3","3-1 wrong bus"
            if a["devnum"]==rom:
                assert (a["idVendor"],a["idProduct"],a["product"],a["serial"])==("2e8a","0003","RP2 Boot","E0C9125B0D9B")
            else:
                assert a["devnum"]!="65" and s.st_ino!=1386981,"not a fresh app instance"
                assert (a["idVendor"],a["idProduct"],a["product"],a["serial"],a["speed"])==(
                    "cafe","4009",v["PROFILE"]["product"],v["PROFILE"]["serial"],"12"),"unexpected fresh 3-1 tuple"
                if a["bConfigurationValue"]=="1":
                    raw=(q/"descriptors").read_bytes()
                    (p/"r2v2-descriptors.hex").write_text(raw.hex()+"\n")
                    assert len(raw)==185 and raw==want and raw[12:14]==bytes.fromhex("0202"),"unexpected r2v2 descriptor"
                    name=f"/dev/bus/usb/003/{int(a['devnum']):03d}"
                    n=Path(name).lstat()
                    assert stat.S_ISCHR(n.st_mode) and a["dev"]==f"{os.major(n.st_rdev)}:{os.minor(n.st_rdev)}","USB node does not match 3-1"
                    row.update(descriptorSHA256=hashlib.sha256(raw).hexdigest(),
                               char=dict(path=name,fsDev=n.st_dev,inode=n.st_ino,rdev=a["dev"]),strings={})
                    for num,x in ((0,b"Diagnostics"),(2,b"Music")):
                        it=(q/f"3-1:1.{num}").resolve(strict=True)
                        name=it/"interface"
                        got=name.read_bytes()
                        assert it.parent==q and got.rstrip(b"\n")==x, "incorrect actual interface string"
                        row["strings"][str(num)]=dict(path=str(name),actualHex=got.hex())
                    meta=dict(candidate=v["CANDIDATE"],profile=v["PROFILE"],
                              generation=dict(v["PROFILE"],bus=3,address=int(a["devnum"])),
                              refs=dict(buildLoad="hardware_testing/T060-load-native/ original entry + T060-ROM-check-native/ identity and idle + T060-writer-native/ exact writer + T060-capture-native/ exact normal boot",
                                  linkedResetProof="builder/T057-907b644dc8dd.md and exact canonical build manifest",
                                  oracle="architect/T023-release.json and T042-release.json; T050 restore derivative",
                                  loadLifecycleControl=None,hostEvents=None,hostCoverage=None))
                    bind=runpy.run_path("t007-helper.py")["snapshot"](meta)
                    assert bind["descriptorHex"]==want.hex()
                    assert q.stat().st_ino==s.st_ino and (q/"descriptors").read_bytes()==raw
                    assert (q/"devnum").read_text().strip()==a["devnum"]
                    (p/"r2v2-identity.json").write_text(json.dumps(row)+"\n")
                    (p/"before-open-binding.json").write_text(json.dumps(bind)+"\n")
                    Path("meta.json").write_text(json.dumps(meta)+"\n")
                    print(json.dumps(row),flush=True)
                    break
        except FileNotFoundError:
            f.write(json.dumps(dict(us=time.monotonic_ns()//1000,state="absent-or-incomplete"))+"\n"); f.flush()
        time.sleep(.025)
    else:
        raise TimeoutError("no fresh exact r2v2 configured and bound at 3-1")
PY
zero_ok || stop 'Zero changed after boot'
cat /sys/bus/usb/devices/3-2/descriptors | sha256sum >"$D/zero-after-descriptor.sha"
grep -q '^f695477c44bb7eaf18a11dfd097f7b3362ad04372fe93ac6f08a9f89d2f94e6a ' "$D/zero-after-descriptor.sha" || stop 'Zero descriptor changed'
addr="$(python3 -I -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["devnum"])' "$D/r2v2-identity.json")"
[ "$(ident 3-1)" = "3|$addr|cafe:4009|5044187858B16B0C|MiniMIDI V2 Reentry YD r2v2" ] && zero_ok || stop 'fresh tuple changed before collector'
touch "$D/boot-identity-pass"
phase=first-and-only-T058-liveness
python3 -I -B -u collector.py --native-authorized --base base.py --t007-helper t007-helper.py \
  --release release.json --oracle oracle.json --amend-release amend-release.json --amend-json amend-oracle.json \
  --amend-doc amend-doc.md --manifest build-manifest.json --descriptors linked-descriptors.bin --meta meta.json \
  >"$D/capture.jsonl" 2>"$D/capture.stderr" && crc=0 || crc=$?
echo "Exact native T058 exit=$crc (any partial result retained; no retries)"
python3 -I -B - "$D/capture.jsonl" <<'PY'
import json,sys
for s in open(sys.argv[1]):
    r=json.loads(s)
    if r["kind"]=="error": print(r)
    if r["kind"]=="receipt":
        print("oldPrefixMatched",r["oldPrefixMatched"],"hostLiveness",r["hostLiveness"],"frames",len(r["frames"]),
              "raw IO",len(r["io"]),"old epochs",len(r["epochs"]),"post-cut opens/writes",r["postCutAppOpens"],r["postCutAppWrites"])
        print("j2Ready",r["j2Ready"],"errors",r["errors"])
        print("cut", {k:v for k,v in r["cut"].items() if k not in ("localSamples","projectionPending")})
        print("lifecycle",r["lifecycle"])
PY
exit "$crc"
