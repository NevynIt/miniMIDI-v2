"""Generate narrow shims in the private build tree. No vendor tree changes."""
from pathlib import Path
import sys
b=Path(sys.argv[1])
u=b/'labs/usb-descriptors'
src=(u/'r112/rack.hpp').read_text()
disc=src[src.index('namespace rack'):src.index('static void gone')]
disc=disc[:disc.index('    if(d.port==1')]+disc[disc.index('    if(d.port!=2'):]
disc=disc.replace('mmb1::crc32','disk::crc')
alt=src[src.index('static bool alt'):src.index('static void panic')]
info=src[src.index('static void info()'):].split('\n}',1)[0]+'\n}\n'
(b/'card.inc').write_text(disc+alt+info+'}\n')
host=(b/'host.inc').read_text()
host=host.replace('static void fingerprint(', 'static void detach136(unsigned);\nstatic void fingerprint(')
host=host.replace('if (a < std::size(topology)) fingerprint(a,d);','').replace('    return a < std::size(topology) && d->wTotalLength','    bool ok = a < std::size(topology) && d->wTotalLength')
host=host.replace('d->wTotalLength);','d->wTotalLength);\n    if(ok) fingerprint(a,d);\n    return ok;')
host=host.replace('void tuh_umount_cb(uint8_t a) {','void tuh_umount_cb(uint8_t a) {\n    detach136(a);')
(b/'transport.inc').write_text(host)
# On this library some XML instruments express EOF by frame count and
# boolean values by 0/1. Only accept that precise boundary, never past EOF.
ds=b/'labs/mmedia/r134/decent.hpp'
s=ds.read_text()
if 'R136 EOF' not in s:
    assert 'if (a >= b || b > w.frames)' in s
    s=s.replace('if (a >= b || b > w.frames)', '''// R136 EOF
    if (b == w.frames + 1) { --b; j.s->warnings |= clipped; }
    if (a >= b || b > w.frames)''')
    s=s.replace('if (left < a || right > b || left >= right)', '''if (right == w.frames + 1 && b == w.frames) { --right; j.s->warnings |= clipped; }
      if (left < a || right > b || left >= right)''')
    ds.write_text(s.replace('!strcmp(v, "true")','!strcmp(v, "1") || !strcmp(v, "true")').replace('!strcmp(v, "false")','!strcmp(v, "0") || !strcmp(v, "false")'))
# R134_SMALL validates up to 32 regions. Do not spend RAM on 128 starts.
sampler=b/'labs/dsp-vm/sampler/player.hpp'
s=sampler.read_text()
if 'MaxStarts = 128' in s:
    sampler.write_text(s.replace('MaxStarts = 128','MaxStarts = 32'))
