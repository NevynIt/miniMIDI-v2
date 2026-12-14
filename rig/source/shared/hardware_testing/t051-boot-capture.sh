#!/bin/sh
# T051 PM #1002 conditional after reviewed load; exactly one normal reset and one guarded v3 call.
set -eu
umask 077
export LC_ALL=C
H="$TINYRIG_SHARED/hardware_testing"
L="$H/T051-load-native"
D="$H/T051-capture-native"
mkdir "$D"
w="$(mktemp -d)"
exec 3>&1
phase=verify-accepted-load-and-held-ROM
cleanup() {
  ret=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$ret" "$phase" "$(date -u +%FT%TZ)" >>"$D/boot-capture.log"
  rm -rf "$w"
  cat "$D/boot-capture.log" >&3
  exit "$ret"
}
trap cleanup EXIT
cd "$w"
exec >>"$D/boot-capture.log" 2>&1
stop() { echo "T051 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
echo "utc_start=$(date -u +%FT%TZ)"
echo 'T051 conditional normal boot and one native attempt: no driver detach, ALSA reopen, extra SET1, recovery, or global change.'
[ -f "$L/verify-pass" ] || stop 'missing accepted verified-load gate'
grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$L/runner-status.txt" || stop 'unacceptable load runner status'
grep -q '^runner_exit=0 phase=verified-load-only-still-ROM ' "$L/verified-load.log" || stop 'wrong load phase'
grep -q 'Entire raw writer log reviewed: 14 progress lines, final OK, no other output' "$L/verified-load.log" || stop 'missing full writer output gate'
B="$TINYRIG_SHARED/builder"
C="$(command -v openocd)"
[ "$C" = /usr/bin/openocd ] || stop 'unexpected tool executable'
cp "$H/t017-rom-guard.py" rom-guard.py
cp "$H/t038-collector-v3.c" collector.c
cp "$B/T041-2f07b0374fce-build-manifest.json" build-manifest.json
base64 -d "$B/T041-2f07b0374fce-usb-descriptors.b64" > pcm-descriptors.bin
cat "$H/t046-collector-v3.elf.b64.part0" "$H/t046-collector-v3.elf.b64.part1" | base64 -d > pcm-collector
chmod 700 pcm-collector
cat >inputs.sha256 <<HASH
60f73fc60399cf9335c3ddf04ec8627493a6fa6baa5e6197900e596e7443057f  $C
3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346  /usr/share/openocd/scripts/target/rp2040.cfg
5ed9c067fe55b6c0ea04a8d9c1dd078a6afd4b8cafafcde39da211bcc175c657  /usr/share/openocd/scripts/interface/cmsis-dap.cfg
aad132008735bbafea3d18a304632c638f0fb99bfc19530c9f577eda2b10410a  /usr/share/openocd/scripts/target/swj-dp.tcl
d09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf  rom-guard.py
68b4666c012647fb50a43b631c8d8fad925c1ed260cf17aefbc709ae80d99b3c  collector.c
39f931ab64b69587bbb094da23bf3263a78a114c10fdfc17d0d0c36786fe9882  pcm-collector
eea95a042dc98ec1320ca0083e4f5b1f46dfd949c82c3fc6b110b71854b61473  build-manifest.json
3d190429ba80140113571705cbefa84691877225e678bf4fe0b6aad877975189  pcm-descriptors.bin
d253dcc1a23c12d514571d2756cdaef3439bc0eb8d484ede684b6ce97fdac2be  $L/verified-load.log
a49172a06ae3fefd4a1c2ff5a3c19e26620a2d966f2bc038e08fcc49215cfeb9  $L/picotool-load-raw.log
5716b5915d59bf02b4c3575ec5cdb970c390ae792b08ceb87bb5b3e5f85da21c  $L/exact-post-load-rom-instance
98be37e94da18f571e4ae6ade9b29d5f5a0090e9e4e19b9b1cc9f461b028720b  $L/abi-check.log
dacf29b432b204bbd6c240ac92f1aa34220bf790e178d655e9e835069a8741f9  $L/post-load-rom-tuple.json
HASH
sha256sum -c inputs.sha256
sha256sum "$H/t051-boot-capture.sh"
rom="$(ident 3-1)"; probe="$(ident 3-2)"
echo "held ROM 3-1: $rom"; echo "Zero 3-2: $probe"
[ "$rom" = '3|64|2e8a:0003|E0C9125B0D9B|RP2 Boot' ] &&
  [ "$rom" = "$(cat "$L/exact-post-load-rom")" ] || stop 'wrong held ROM instance'
[ "$probe" = '3|42|2e8a:000c|5044466888A8CC1C|Debugprobe on Pico (CMSIS-DAP)' ] &&
  [ "$probe" = "$(cat "$L/exact-zero")" ] || stop 'wrong Zero'
python3 -I -B rom-guard.py 63 >"$D/rom-before-reset.json"
cmp "$D/rom-before-reset.json" "$L/post-load-rom-tuple.json"
cp rom-descriptors.hex "$D/rom-descriptors.hex"
cmp "$D/rom-descriptors.hex" "$L/rom-descriptors.hex"
{
 stat -Lc '%d:%i' /sys/bus/usb/devices/3-1
 stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/064
} >"$D/rom-instance.txt"
cmp "$D/rom-instance.txt" "$L/exact-post-load-rom-instance"
zero_ok() {
  [ "$probe" = "$(ident 3-2)" ] &&
  [ "$(stat -Lc '%d:%i' /sys/bus/usb/devices/3-2)" = '158:458308' ] &&
  [ "$(stat -Lc '%d:%i:%t:%T' /dev/bus/usb/003/042)" = '7:2425:bd:129' ]
}
[ "$rom" = "$(ident 3-1)" ] && zero_ok || stop 'tuple changed before reset'
phase=separate-single-stock-reset-run
"$C" -c noinit -f /usr/share/openocd/scripts/interface/cmsis-dap.cfg -c 'adapter serial 5044466888A8CC1C' \
   -f /usr/share/openocd/scripts/target/rp2040.cfg -c 'adapter speed 1000' -c 'gdb_port disabled' \
   -c 'tcl_port disabled' -c 'telnet_port disabled' -c init -c 'reset run' -c shutdown \
   >"$D/openocd-reset-run.log" 2>&1 && rc=0 || rc=$?
echo "OpenOCD reset run exit=$rc"
cat "$D/openocd-reset-run.log"
[ "$rc" -eq 0 ] || stop 'normal reset failed'
grep -Fq 'serial=5044466888A8CC1C' "$D/openocd-reset-run.log" || stop 'missing selected adapter'
grep -Fq 'shutdown command invoked' "$D/openocd-reset-run.log" || stop 'missing shutdown'
if grep -Eiq '(^Error|reset failed|unable|cannot)' "$D/openocd-reset-run.log"; then stop 'unexpected reset diagnostic'; fi
phase=fresh-p1v1-passive-identity
python3 -I -B - "$D" <<'PY'
import os,hashlib,json,sys,stat,time
from pathlib import Path
p=Path(sys.argv[1]); u=Path("/sys/bus/usb/devices")
d=u/"3-1"; want=Path("pcm-descriptors.bin").read_bytes()
keys=("busnum","devnum","idVendor","idProduct","serial","product","manufacturer","bConfigurationValue","dev","speed")
end=time.monotonic()+10
with (p/"enumeration-samples.jsonl").open("w") as f:
    while time.monotonic()<end:
        try:
            q=d.resolve(strict=True); s=q.stat()
            a={k:(q/k).read_text().rstrip("\n") for k in keys}
            row=dict(us=time.monotonic_ns()//1000,ino=s.st_ino,path=str(q),**a)
            f.write(json.dumps(row)+"\n"); f.flush()
            assert a["busnum"]=="3","3-1 wrong bus"
            if a["devnum"]=="64":
                assert (a["idVendor"],a["idProduct"],a["product"],a["serial"])==("2e8a","0003","RP2 Boot","E0C9125B0D9B")
            else:
                assert a["devnum"]!="63" and s.st_ino not in (1383902,1385967),"not a fresh app instance"
                assert (a["idVendor"],a["idProduct"],a["product"],a["serial"],a["manufacturer"],a["speed"])==(
                    "cafe","4009","MiniMIDI V2 PCM IN YD p1v1","5044187858B16B0C","MiniMIDI","12"),"unexpected fresh 3-1 tuple"
                if a["bConfigurationValue"]=="1":
                    raw=(q/"descriptors").read_bytes()
                    (p/"p1v1-descriptors.hex").write_text(raw.hex()+"\n")
                    assert len(raw)==145 and raw==want and raw[12:14]==bytes.fromhex("0103"),"unexpected p1v1 descriptor"
                    name=f"/dev/bus/usb/003/{int(a['devnum']):03d}"
                    n=Path(name).lstat()
                    assert stat.S_ISCHR(n.st_mode) and a["dev"]==f"{os.major(n.st_rdev)}:{os.minor(n.st_rdev)}","USB node does not match 3-1"
                    row.update(descriptorSHA256=hashlib.sha256(raw).hexdigest(),
                               char=dict(path=name,fsDev=n.st_dev,inode=n.st_ino,rdev=a["dev"]),interfaces={})
                    for i in (0,1):
                        z=(q/f"3-1:1.{i}").resolve(strict=True)
                        assert z.parent==q and (z/"bInterfaceClass").read_text().strip()=="01"
                        inf={k:(z/k).read_text().strip() for k in ("bInterfaceNumber","bAlternateSetting","bInterfaceSubClass")}
                        sym=z/"driver"
                        inf["driver"]=str(sym.resolve(strict=True)) if sym.is_symlink() else None
                        v=z/"interface"; inf["cachedStringHex"]=v.read_bytes().hex() if v.is_file() else None
                        row["interfaces"][str(i)]=inf
                    assert row["interfaces"]["0"]["bInterfaceSubClass"]=="01" and row["interfaces"]["1"]["bInterfaceSubClass"]=="02"
                    assert q.stat().st_ino==s.st_ino and (q/"descriptors").read_bytes()==raw
                    assert (q/"devnum").read_text().strip()==a["devnum"]
                    (p/"p1v1-identity.json").write_text(json.dumps(row)+"\n")
                    print(json.dumps(row),flush=True)
                    break
        except FileNotFoundError:
            f.write(json.dumps(dict(us=time.monotonic_ns()//1000,state="absent-or-incomplete"))+"\n"); f.flush()
        time.sleep(.025)
    else:
        raise TimeoutError("no fresh exact p1v1 configured at 3-1")
PY
zero_ok || stop 'Zero changed after boot'
cat /sys/bus/usb/devices/3-2/descriptors | sha256sum >"$D/zero-after-descriptor.sha"
grep -q '^f695477c44bb7eaf18a11dfd097f7b3362ad04372fe93ac6f08a9f89d2f94e6a ' "$D/zero-after-descriptor.sha" || stop 'Zero descriptor changed'
addr="$(python3 -I -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["devnum"])' "$D/p1v1-identity.json")"
[ "$(ident 3-1)" = "3|$addr|cafe:4009|5044187858B16B0C|MiniMIDI V2 PCM IN YD p1v1" ] && zero_ok || stop 'fresh tuple changed before collector'
touch "$D/boot-identity-pass"
phase=first-and-only-v3-without-detach
./pcm-collector --native-authorized "$addr" T041-2f07b0374fce \
  4e2a2f42ca1c4edb333a4686b658b759293c3c6d431e936365f6b8dd541002bd \
  eea95a042dc98ec1320ca0083e4f5b1f46dfd949c82c3fc6b110b71854b61473 \
  >"$D/capture.jsonl" 2>"$D/capture.stderr" && crc=0 || crc=$?
echo "Exact native v3 exit=$crc (any blocked/partial result retained; no retries)"
python3 -I -B - "$D/capture.jsonl" <<'PY'
import collections,json,sys
k=collections.Counter()
for line in open(sys.argv[1]):
    x=json.loads(line); label=x['kind']; k[label]+=1
    if label in ("guard","owner","handle-lifetime","verdict") and (label!="guard" or not x["ok"]):
        print(json.dumps(x,separators=(",",":")))
print("Capture row counts",dict(k))
PY
exit "$crc"
