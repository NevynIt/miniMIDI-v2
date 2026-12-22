"""Reproduce the R103 writer with one immutable Atlas destination and manifest."""
from pathlib import Path
import zlib, hashlib, sys
base=Path(__file__).resolve().parents[1]
writer=base/'build-r133/labs/object-store/r103/hub'
def patch(name,*pairs):
    path=writer/name
    text=path.read_text()
    for a,b in pairs:
        assert a in text,a
        text=text.replace(a,b)
    path.write_text(text)

from msc import protect

def emit(b):
    pack=base/'build-r132'
    listed=(pack/'files.sha256').read_bytes()
    assert hashlib.sha256(listed).hexdigest()=='1b564e9489dcdf37c2fb6aeb708245638ee03bbad72c7b1fdb3a60b37920c6b8'
    parts=[]
    for line in listed.decode().splitlines():
        sha,name=line.split('  ./')
        data=(pack/'folder'/name).read_bytes()
        assert hashlib.sha256(data).hexdigest()==sha and 0<len(data)<=8320
        parts.append((name,data))
    assert len(parts)==135
    parts.sort(key=lambda p:p[0]=='manifest.json')
    with (b/'kit/stage.h').open('w') as f:
        rows=[]
        for i,(name,data) in enumerate(parts):
            f.write('alignas(4) static constexpr uint8_t data%d[]={\n'%i)
            for k in range(0,len(data),32):
                f.write(','.join(map(str,data[k:k+32]))+',\n')
            f.write('};\n')
            rows.append('{"miniMIDI/NATIVE01/%s",data%d,%d,0x%08xu},'%(name,i,len(data),zlib.crc32(data)))
        f.write('static const Part parts[]={\n'+'\n'.join(rows)+'\n};\n')
    protect(b/'tinyusb-next/src/class/msc/msc_host.c')

if len(sys.argv)>1:
    emit(Path(sys.argv[1]))
    sys.exit()

patch('build.sh',('git -C ../../../.. archive','git -C "$(git rev-parse --show-toplevel)" archive'),
      ('python3 stage.py',f'python3 "{base}/r133/writer.py"'))
patch('stage.hpp',('add-night8','add-native01'),('NIGHT8     ','NATIVE01   '),('NIGHT8','NATIVE01'),
      ('freeClusters == 6314','freeClusters == 6177'),('6320','6314'),('contents[65536]','contents[8320]'),
      ('static bool authorize()',r'''static bool night() {
#ifndef SYNTHETIC
  UINT n=0;
  if (f_open(&file,"miniMIDI/NIGHT8/INDEX.TXT",FA_READ)) return false;
  bool ok=f_size(&file)==100 && !f_read(&file,contents,100,&n) && n==100 &&
          mmb1::crc32(contents,100)==0xa5bdd440;
  return !f_close(&file) && ok;
#else
  return true;
#endif
}
static bool authorize()'''),
      ('!mirrors() || freeClusters','!mirrors() || !night() || freeClusters'),
      ('added == 1 && !failed;', 'added == 1 && !failed &&\n         !aborting && f_mkdir("miniMIDI/NATIVE01/Modules")==FR_OK;'),
      ('syncs >= 5','syncs >= 137'),('ok && mirrors()', 'ok && night() && mirrors()'),
      ('auto sync = f_sync', 'if (!ok || failed || lost || aborting) return false;\n  auto sync = f_sync'),
      ('auto close = f_close','if (sync || failed || lost || aborting) return false;\n  auto close = f_close'))
patch('rehearse.cpp',('54857','54863'),('NIGHT8     ','NATIVE01   '),('#include "inspect.hpp"','#define SYNTHETIC\n#include "inspect.hpp"'))
patch('panel.cpp',('> 90000','> 270000'),('build=USB103','build=R133W'),
      ('ms() - started);\n      leave();','ms() - started);\n      leave(!ok);'))
