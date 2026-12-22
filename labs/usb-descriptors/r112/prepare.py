"""Generate an instrumented R102 desk and a private copy of the pinned host."""
from pathlib import Path
import sys
b=Path(sys.argv[1])
src=Path('r102')
def put(p,t):
    if not p.exists() or p.read_text()!=t:
        p.write_text(t)
def one(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)
s=(src/'alpha.cpp').read_text()
s=one(s,'120000000','R112_KHZ * 1000u')
s=one(s,'120000, true','R112_KHZ, true')
s=one(s,'build=R102A rev=2','build=R112A rev=1 variant=" VARIANT "')
s=one(s,'static Device topology','#include "rack.hpp"\nstatic Device topology')
s=one(s,'    return a < std::size(topology) && d->wTotalLength <= CFG_TUH_ENUMERATION_BUFSIZE &&\n           topology[a].scan(a, reinterpret_cast<const uint8_t *>(d), d->wTotalLength);','''    if (a >= std::size(topology) || d->wTotalLength > CFG_TUH_ENUMERATION_BUFSIZE ||
        !topology[a].scan(a, reinterpret_cast<const uint8_t *>(d), d->wTotalLength)) return false;
    rack::discover(topology[a], reinterpret_cast<const uint8_t *>(d));
    return true;''')
s=one(s,'void tuh_umount_cb(uint8_t a) {','void tuh_umount_cb(uint8_t a) {\n    rack::gone(a);')
s=one(s,'if (!strcmp(s, "id"))','if (usb && rack::handle(s)) return;\n    if (!strcmp(s, "id"))')
s=one(s,'host.poll();','host.poll();\n            rack::service();')
s=one(s,'setup(32, alphaID);','setup(32, alphaID);\n    rack::init();')
s=one(s,'240000000','1200000000')
# Clear last-state only under the baseline conditions. No stress pause command.
s=one(s,'n >= 7','n >= 1')
put(b/'alpha.cpp',s)
s=(b/'source/labs/object-store/r103/preload.hpp').read_text()
s=one(s,'memcpy(dst, packet, 512 * n);','''map_bank(arena, dst, pos, n);
    memcpy(dst, packet, 512 * n);''')
s=one(s,'usb_bank::boot.detached(addr);','usb_bank::boot.detached(addr); lost_drive(addr);')
s=one(s,'f_mount(&fs, "", 1) == FR_OK && check()', '''f_mount(&fs, "", 1) == FR_OK &&
              fs.fs_type==FS_FAT16 && fs.volbase==32 && fs.database==544 && fs.csize==64 && check()''')
put(b/'preload.hpp',s)
