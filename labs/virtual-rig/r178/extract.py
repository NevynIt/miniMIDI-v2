"""Run from the verified Android source tree after mobile-runtime.py."""
from pathlib import Path
import shutil
here=Path(__file__).resolve().parent
r=Path('out/runtime')
shutil.copy(here/'media.hpp',r)
p=r/'mobile.hpp'
s=p.read_text().replace('#include <cmath>','#include <cmath>\n#include "media.hpp"').replace('std::vector<short>','crossing::PCM')
s=s.replace('    Patch copy = patch;', '''    if(programGM(patch)>=0 && gmPcm.empty())return Status::unavailable;
    if(pocket(patch)>=0 && bank[64+pocket(patch)].empty())return Status::unavailable;
#ifdef CROSSING_SMALL
    if(pages.size()>=20)return Status::memory;
#endif
    Patch copy = patch;''')
s=s.replace('      Note n{};', '''#ifdef CROSSING_SMALL
      if(demand().voices>=12)return Status::voices;
#endif
      Note n{};''')
s=s.replace('        for(int j=firstZone[gm];','''#ifdef CROSSING_SMALL
        unsigned layers=0;
        for(int j=firstZone[gm];j<firstZone[gm+1];++j)
          layers+=int(a)>=zones[j].low && int(a)<=zones[j].high;
        if(layers+demand().voices>12)return Status::voices;
#endif
        for(int j=firstZone[gm];''')
p.write_text(s)
p=r/'vendor/r160/mini/sequencer.hpp'
s=p.read_text()
for old,new in [('65535','192'),('255','16'),('INT32_MAX','32')]:
    import re
    s=re.sub(r'((?:maxRows|maxPasses|queueSize|maxVoices) = )'+old+r'\b',r'\1CROSSING_LIMIT('+old+','+new+')',s)
p.write_text('#ifdef CROSSING_SMALL\n#define CROSSING_LIMIT(a,b) b\n#else\n#define CROSSING_LIMIT(a,b) a\n#endif\n'+s)
p=r/'player.cpp'
p.write_text(p.read_text().replace('      hits.push_back','''#ifdef CROSSING_SMALL
      if(hits.size()>=4)return fail("stream capacity");
#endif
      hits.push_back'''))
s=Path('src/engine.cpp').read_text()
s=s[:s.index('JNI(font)')]+s[s.index('JNI(view)'):s.index('// The unmodified reference')]
s=s.replace('#include <jni.h>','').replace('#include "wave.hpp"','')
s=s[:s.index('jbyteArray bytes')]+s[s.index('unsigned save'):]
s=s[:s.index('bool sample(')]+s[s.index('bool action('):]
s=s[:s.index('JNI(view)')]+'''extern "C" void view(int *out, Byte *lamps, int which){
  if(!deck || unsigned(which)>1)return;
'''+s[s.index('  auto &d = *deck;',s.index('JNI(view)')):]
s=s.replace('e->SetByteArrayRegion(lamps, 0, 293, (jbyte *)&f);','memcpy(lamps,&f,293);').replace('e->SetIntArrayRegion(out,0,std::min(352,int(e->GetArrayLength(out))),v);','memcpy(out,v,352*sizeof(int));')
Path('out/control.cpp').write_text(s+'\n#include "api.inc"\n')
# Keep the Android dispatch table available with a file-backed project and tape.
s=Path('out/control.cpp').read_text().replace('  Deck() :','  explicit Deck(mm160::Store pages) : p({this,observe,external,pages}) {}\n  Deck() :')
s=s.replace('  bool open() {\n    if (!p.open(mm161::Source::bytes(image.data(), image.size())))','''  bool open() {return open(mm161::Source::bytes(image.data(),image.size()));}
  bool open(mm161::Source src) {
    if (!p.open(src))''')
s=s.replace('    d.queue.push_back', '''#ifdef CROSSING_SMALL
    if(d.queue.size()>=128)return false;
#endif
    d.queue.push_back''')
Path('out/control.cpp').write_text(s)
# Bare Arm newlib uses unsigned long for uint32_t. Store uses exact-width callbacks.
p=Path('out/control.cpp')
p.write_text(p.read_text().replace('sync(void *, unsigned)', 'sync(void *, uint32_t)').replace('void *ctx, unsigned id, unsigned page','void *ctx, uint32_t id, uint32_t page'))
