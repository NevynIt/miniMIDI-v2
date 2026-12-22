"""Generate the four create-only files for the one-shot SRAM writer."""
from pathlib import Path
import zlib,sys,zipfile
b=Path(sys.argv[1])
with zipfile.ZipFile(b/'NIGHT8-USB.zip') as archive:
    assert archive.namelist()==['miniMIDI/NIGHT8/'+n for n in ('BANK.BIN','HALO.BIN','LICENSE.TXT','INDEX.TXT')]
    with (b/'kit/stage.h').open('w') as f:
        rows=[]
        for i,name in enumerate(archive.namelist()):
            data=archive.read(name)
            f.write('alignas(4) static constexpr uint8_t data%d[]={\n'%i)
            for k in range(0,len(data),32):
                f.write(','.join(map(str,data[k:k+32]))+',\n')
            f.write('};\n')
            rows.append('{"%s",data%d,%d,0x%08xu},'%(name,i,len(data),zlib.crc32(data)))
        f.write('static const Part parts[]={\n'+'\n'.join(rows)+'\n};\n')
