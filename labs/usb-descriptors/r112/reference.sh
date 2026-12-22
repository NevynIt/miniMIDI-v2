#!/usr/bin/env bash
# Independent R105 performance test, using its simulated R104 reply and
# no bench I/O. Calculate the exact wire payload signature after gain.
set -euo pipefail
cd "$(dirname "$0")/../build/r112/source/labs/apc-emulator"
python3 - <<'PY'
from pathlib import Path
src=Path('r105/test.cpp').read_text()
fn='''    auto *f=fopen("../../../reference.pcm","wb");
    assert(f && fwrite(bytes,1,audio.size()*2,f)==audio.size()*2);
    assert(!fclose(f));
    unsigned sig=2166136261u,left=0,right=0,peak=0;
    for (unsigned i=0;i<audio.size();i+=96) {
      unsigned c=0xffff;
      for(unsigned j=i;j<i+96;j++){
        int gain=audio[j]/128;
        if(gain) (++(j%2?right:left));
        peak=std::max(peak,unsigned(abs(gain)));
        c^=uint16_t(gain);
        for(unsigned n=0;n<16;n++) c=(c>>1)^((c&1)?0xa001:0);
      }
      sig=(sig^(c^0xffff))*16777619u;
    }
    printf("USB blocks=%u hash=%08x left=%u right=%u peak=%u\\n",
       unsigned(audio.size()/96),sig,left,right,peak);
'''
assert src.count('if (mode == Good) {')==1
Path('../../../reference.cpp').write_text(src.replace('if (mode == Good) {','if (mode == Good) {\n'+fn))
PY
g++ -std=c++20 -O3 -Ibuild/r101 -Ir105 -I../patchbay/include -I../sequencer/include \
  -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti \
  ../../../reference.cpp ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp -o ../../../reference
../../../reference | tee ../../../reference.log
