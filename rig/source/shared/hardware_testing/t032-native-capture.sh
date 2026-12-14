#!/bin/sh
# T032 one native runtime/traffic call. No reset, USB loader or fallback.
set -eu
umask 077
export LC_ALL=C
share="$TINYRIG_SHARED/hardware_testing"
dest="$share/T032-traffic-native"
boot="$share/T031-boot-native"
load="$share/T031-rom-load-native"
mkdir "$dest"
work="$(mktemp -d)"
exec 3>&1
phase=verify-exact-r2v1-and-bindings
cleanup() {
  rc=$?
  trap - EXIT
  printf 'runner_exit=%s phase=%s utc_end=%s\n' "$rc" "$phase" "$(date -u +%FT%TZ)" >> "$dest/traffic.log"
  if [ -f "$work/meta.json" ]; then cp "$work/meta.json" "$dest/meta.json"; fi
  rm -rf "$work"
  cat "$dest/traffic.log" >&3
  exit "$rc"
}
trap cleanup EXIT
cd "$work"
exec >> "$dest/traffic.log" 2>&1
stop() { echo "T032 STOP: $*"; exit 1; }
ident() {
  d="/sys/bus/usb/devices/$1"
  printf '%s|%s|%s:%s|%s|%s\n' "$(cat "$d/busnum")" "$(cat "$d/devnum")" \
      "$(cat "$d/idVendor")" "$(cat "$d/idProduct")" "$(cat "$d/serial")" "$(cat "$d/product")"
}
echo "utc_start=$(date -u +%FT%TZ)"
echo 'T020 still lacks qualified host event feed. This is the one runtime/traffic experiment; no extra target cycle.'
[ -f "$load/verify-pass" ] && [ -f "$boot/boot-identity-pass" ] || stop "missing accepted load/boot receipts"
for f in "$load/runner-status.txt" "$boot/runner-status.txt"; do
  grep -qx 'runner_exit=0; timed_out=false; truncated=false' "$f" || stop "unacceptable runner receipt at $f"
done
cp "$share/t026-collect.py" collector.py
cp "$share/t007-acquire.py" t007-helper.py
cp "$share/t031-identity.py" identity.py
cp "$share/t031-linked-descriptors.hex" .
cp "$share/t031-meta-template.json" template.json
cp "$TINYRIG_SHARED/architect/T023-release.json" release.json
cp "$TINYRIG_SHARED/architect/T023-oracle.json" oracle.json
cp "$TINYRIG_SHARED/builder/T029-5349e8089ef9-build-manifest.json" build-manifest.json
cat > input.sha256 <<'HASH'
feff654b0cfa1bcf7be39349d0bff41a6bc978d8ae08ab61f3c7261d19daad5c  collector.py
05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9  t007-helper.py
7cb13fa4cd7362c1184911b47f17cabef9074b5db3f31dbde4b2db041a60c3e6  identity.py
43838a3564ffc3317c07c9620c27e699860c8b13de446fe512e09fecc0a2c9fb  t031-linked-descriptors.hex
c97f925bde4f233a47353a1f3609d37ac51eac8996e30d803613f63bc2941ff6  template.json
297487434b3a7eb04b846f478d45cd0a6c3ec17939ae490d5eb1053af37e36a8  release.json
d6916e08968164f248729c9ce1c3419f7f8b0d7d861779127de4826b26f95599  oracle.json
a72e62b67812a67468acd0cdcc56fdd015656fd868d28f4080d61c4d736205d2  build-manifest.json
HASH
sha256sum -c input.sha256
sha256sum "$share/t032-native-capture.sh"
before="$(ident 3-1)"; probe="$(ident 3-2)"
echo "old epoch 3-1: $before"; echo "Zero 3-2: $probe"
[ "$before" = "3|61|cafe:4009|5044187858B16B0C|MiniMIDI V2 Reentry YD r2v1" ] || stop "not the same exact booted generation"
[ "$probe" = "3|42|2e8a:000c|5044466888A8CC1C|Debugprobe on Pico (CMSIS-DAP)" ] || stop "Zero changed"
python3 -I -B identity.py r2-after 61 t031-linked-descriptors.hex "$dest"
cmp "$dest/r2-after-identity.json" "$boot/r2-after-identity.json"
cmp "$dest/r2-after-descriptors.hex" "$boot/r2-after-descriptors.hex"
python3 -I -B - "$dest" <<'PYMETA'
import json
from pathlib import Path
import runpy
import sys
dest=Path(sys.argv[1])
meta=json.loads(Path("template.json").read_text())
obs=json.loads((dest/"r2-after-identity.json").read_text())
assert meta["candidate"]["descriptorSHA256"]==obs["descriptorSHA256"]
assert meta["generation"]["address"] is None
g=obs["usb"]
assert g["address"]==61 and {k:v for k,v in g.items() if k not in ("address","bus")}==meta["profile"]
meta["generation"]=g
snapshot=runpy.run_path("t007-helper.py")["snapshot"](meta) # metadata/stat only
assert snapshot["descriptorHex"]==Path("t031-linked-descriptors.hex").read_text().strip()
assert all(meta["refs"][k] is None for k in ("loadLifecycleControl","hostEvents","hostCoverage"))
(dest/"pre-open-binding-snapshot.json").write_text(json.dumps(snapshot,indent=2)+"\n")
Path("meta.json").write_text(json.dumps(meta,indent=2)+"\n")
print("Read-only first epoch bindings match candidate:",snapshot["streams"])
PYMETA
[ "$before" = "$(ident 3-1)" ] && [ "$probe" = "$(ident 3-2)" ] || stop "tuple changed before one-shot collector"
phase=first-and-only-T026
python3 -I -B -u collector.py --native-authorized --release release.json --oracle oracle.json --meta meta.json --t007-helper t007-helper.py \
    > "$dest/capture.jsonl" 2> "$dest/capture.stderr" && crc=0 || crc=$?
echo "T026 collector exit=$crc"
python3 -I -B - "$dest/capture.jsonl" <<'PYOUT'
import json,sys
for line in open(sys.argv[1]):
    x=json.loads(line)
    if x["kind"]=="receipt":
        print("completeTrafficLocal:", x["completeTrafficLocal"], "frames:",len(x["frames"]),
              "snapshots:",[s["stage"] for s in x["snapshotsDecoded"]])
        print("transport/guard errors:",x["errors"], "residual:", x["residual"])
        print("lifecycle:",x["lifecycle"])
    elif x["kind"]=="error":
        print("preflight error:",x["error"])
PYOUT
exit "$crc"
