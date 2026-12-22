#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
if [[ ! -e inputs/manifest ]]; then
 src=/mnt/data/miniMIDI-parity
 for pair in R163:bc7ce0bae0bcdc9ab75791111f32aa401dad8174f015039a2b7d3a0fdbd9766a R164:ea9b62179247ecc3b5c0f1a6786a2fa80ce1657774e298c2ffb0a58ce1ba4b78; do
  (cd "$src/${pair%:*}"; echo "${pair#*:}  SHA256SUMS" | sha256sum -c --quiet; sha256sum -c --quiet SHA256SUMS)
 done
 mkdir -p inputs/{rp,common/{results,bin}}
 cp "$src"/R163/{*.hpp,*.h,*.cmake,captures.inc,rp.cpp,device.cpp,replay.cpp,dependencies.tar.gz,LICENSE,README.md,REVISION} inputs/rp/
 cp -r "$src"/R164/{runtime,baseline,reference,LICENSE,REVISION,README.md,wasm.cjs} inputs/common/
 cp "$src"/R164/results/{events.csv,baseline.sha256} inputs/common/results/
 cp "$src"/R164/bin/check.wasm inputs/common/bin/
 (cd inputs; find common rp -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum >manifest)
fi
(cd inputs; sha256sum -c --quiet manifest)
mkdir -p build/rp/build
cp inputs/rp/* build/rp/
tar xzf inputs/rp/dependencies.tar.gz -C build/rp/build
# R164 carries two integration changes in graph.hpp. Use only its definitions.
for header in graph.hpp maps.hpp project.hpp adapters.hpp; do
 echo "#include \"vendor/r158/$header\"" >"build/rp/build/inputs/$header"
done
sed -i 's/PICO_STACK_SIZE=0x1000/PICO_STACK_SIZE=0x8000/' build/rp/adapter.cmake
sed -i 's/RP Ports R163/Crossing R166/;s/0x63, 0x01/0x66, 0x01/' build/rp/device.cpp
# Stage byte-clean short messages on the hardware graph. The common player
# consumes them once on its own six roles, including system / DIN.
sed -i 's/{ids.din, Keys | MidiOut/{ids.din, Panel | MidiOut/' build/rp/rp.cpp
cat >>build/rp/rp.cpp <<'CPP'
namespace r163 {
// R164 owns MIDI output maps. Only expose an active, leased TX endpoint.
bool sendHost(Ports &io,Key key,const Event &e){
 for(auto &r:io.routes)
  if(r.epoch && r.choice.key==key && r.choice.kind==Kind::MidiOut){
   auto s=io.devices.get(key);
   return s&&s->port.lease&&Cable::send(hostMidi+(&r-io.routes),e);
  }
 return false;
}
}
CPP
sed -i 's/R163 I\/O example/Crossing v1/;s/id, host, port 0 0, panic/id, state, keys, enable, mute, panic/' build/rp/snapshot.hpp
