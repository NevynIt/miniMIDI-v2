"""Adapt USB Descriptors R96's pinned memory controller inside a private build tree."""
from pathlib import Path
import sys
b=Path(sys.argv[1])
r=b/'source/labs/usb-descriptors/r96/sim'
source=(r/'usb.cpp').read_text().split('int main()')[0]
def sub(a,c):
    global source
    assert source.count(a)==1,a
    source=source.replace(a,c)
sub('0x2817','0x2822')
sub('0x2e8a, 10, bravo','0x09e8, 0x004e, replay::cfg2')
sub('0x09e8, 0x004e, replay::cfg2},\n             {0xf00d, 0x0096, replay::cfg2',
    '0x2e8a, 10, bravo},\n             {0xf00d, 0x103b, replay::cfg3')
sub('} interrupt, in, out;', '} interrupt, in, out, storage;\nvoid advance();')
sub('++ms;','++ms;\n        advance();')
sub('if (c.bRequest == 6 && c.wValue == 0x100)', '''if (c.bmRequestType==0xa1 && c.bRequest==0xfe && addr==nodes[4].addr) {
        assert(len==1); buf[0]=0; return 1;
    } else if (c.bRequest == 6 && c.wValue == 0x100)''')
sub('&interrupt, &in, &out','&interrupt, &in, &out, &storage')
sub('addr != nodes[1].addr && addr != nodes[2].addr','addr != nodes[3].addr && addr != nodes[2].addr')
sub('interrupt : (ep & 128)', 'interrupt : addr==nodes[4].addr ? storage : (ep & 128)')
sub('or the dual-cable ports','or active MIDI and storage classes')
(r/'controller.inc').write_text(source)
(b/'tusb_config.h').write_text('#include "source/labs/usb-descriptors/r96/sim/tusb_config.h"\n#define CFG_TUH_MSC 1\n#define CFG_TUH_MSC_MAXLUN 1\n')

# Use the actual APC show runner and Delta test oracle in a separate translation
# unit. Keep all timing, voices, Panic and event assertions from its Good/Panic
# cases. Change only the bank binding and checks affected by the new material.
show=b/'source/labs/apc-emulator/r105'
source=(show/'test.cpp').read_text().split('int main()')[0]
sub('unsigned rehearsal(Case mode)', 'static unsigned rehearsal(Case mode, const mmb1::Bank *bank)')
sub('  x.init();', '  x.init();\n  m.attacks.bind(bank,&x.flash);')
sub('  assert(!m.seq.transport().playing && m.attacks.hits[1] == 109);','''  assert(!m.seq.transport().playing);
  auto internal=m.attacks.hits[1], external=m.attacks.hits[2];
  assert(internal+external==(bank?113:109));
  assert(external==(!bank?0:bank->find(8)?113:4));
  printf("Eight bars flash=%u external=%u drops=%u held=%u steals=%u ",internal,external,m.drops,
         d.held.load(),m.attacks.steals);''')
sub('assert(!x.start(rig.sink.stamp().epoch));','''{
          assert(!x.start(rig.sink.stamp().epoch));
          for(auto sample:rig.blockSamples)assert(sample==0);
        }''')
source+='''extern "C" void show(const mmb1::Bank *bank) {
    auto crc=rehearsal(Good,bank);
    if(!bank) assert(crc==0xcdca5ba3u);
    else assert(crc==(bank->find(8)?0x69aa1355u:0x2d32d67cu));
    rehearsal(Panic,bank);
}
'''
(show/'show.cpp').write_text(source)
