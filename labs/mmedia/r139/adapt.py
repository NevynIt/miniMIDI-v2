"""Specialize the extracted pins in the build tree. Never edit shared labs."""
import sys
from pathlib import Path

b = Path(sys.argv[1])
stage = sys.argv[2] == 'stage'
base = b/'labs/object-store/r138'
link = b/'build/link.c'
link.write_text(link.read_text().replace('Save138','Save139').replace('Files138','Play139'))
# Keep fallback, recovery, watchdog and the USB descriptors from R137.
voice = b/'labs/stack-boot/r137/voice.c'
voice.write_text(voice.read_text().replace('    if (type == 9 && v)', '''
    extern bool play_packet(const uint8_t *);
    if (play_packet(packet)) { if (type==12) break; continue; }
    if (type == 9 && v)'''))
# R134 can run stock (8) or tuned cache capacity in the same binary.
adapter = b/'labs/mmedia/r134/adapter.hpp'
s, prime = adapter.read_text().split('inline Error prime(')
prime = prime.replace('R12_PAGES','capacity').replace(
    'rolling = Rolling)', 'rolling = Rolling, unsigned capacity = R12_PAGES)').replace(
    'p.load(s.image, s.bytes)', 'p.load(s.image, s.bytes, 0, capacity)')
adapter.write_text(s+'inline Error prime('+prime)
# A separate guard, same FAT/root/metadata checks as the original.
# Specialize only the single new folder and exact allocation budget.
shield = (base/'shield.hpp').read_text()
a = shield.index('    need = 2 +')
z = shield.index('    unsigned run', a)
shield = shield[:a]+'''    need = 1;
    for(unsigned i=0;i<r142::fileCount;i++)
      need += (r142::length(i)+512*csize-1)/(512*csize);
'''+shield[z:]
shield = shield.replace('tide::dir','BANK_DIR').replace('struct Shield','struct BankShield')
shield = shield.replace('namespace files {', '''#include "manifest.hpp"
#include "target.h"
namespace files {''')
shield = shield.replace('u16(', 'bank16(').replace('u32(', 'bank32(')
(base/'bankshield.hpp').write_text(shield)
sd = base/'pi/sd.hpp'
sd.write_text(sd.read_text().replace('#include "shield.hpp"',
    '#include "shield.hpp"\n#include "bankshield.hpp"').replace('Shield *fence','BankShield *fence'))
# Precompute the exact R12 step for the first zone covering each key. This
# removes soft-float exponentiation from one-layer attacks, without changing
# rounding or the choice of key, layer, velocity or stream.
player = b/'labs/dsp-vm/sampler/player.hpp'
s = player.read_text()
a = s.index('            float pitch =')
z = s.index('            incoming +=',a)
step = s[a:z].replace('steps[j] = unsigned','return unsigned')
s = s[:a]+'''            steps[j] = pitchZone[key]==&z ? pitchStep[key] : pitchFor(key,z);
'''+s[z:]
s = s.replace('struct Player {','''struct Player {
    const Region *pitchZone[128]{};
    unsigned pitchStep[128]{};
    static unsigned pitchFor(unsigned key, const Region &z) {
'''+step+'''    }
    void warm() {
        memset(pitchZone,0,sizeof pitchZone);
        for(unsigned i=preset->first;i<preset->first+preset->count;i++) {
            const auto &z=index.zones[i];
            for(unsigned k=z.lo;k<=z.hi && k<128;k++)if(!pitchZone[k]){
                pitchZone[k]=&z;
                pitchStep[k]=pitchFor(k,z);
            }
        }
    }
''')
# Keep the time-critical mixer out of contention with SPI and FAT code in XIP.
for signature in ('void render(', 'void note(', 'bool request()', 'static bool advance('):
    assert s.count(signature)==1
    s=s.replace(signature,'__attribute__((optimize("O3"),section(".time_critical.r139"))) '+signature)
player.write_text(s)
