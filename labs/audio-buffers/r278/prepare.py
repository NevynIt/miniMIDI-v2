from pathlib import Path
src=Path('/mnt/data/Firmware/R280')
b=Path('build')
b.mkdir(exist_ok=True)
code=(src/'run.c').read_text()
head=code[:code.index('#ifdef ALPHA\nstatic uint32_t word')]
head=head.replace('#include "receiver.h"','').replace('#include "catalog.h"','')
tail=code[code.index('__attribute__((naked'):code.index('#if defined(FAULT)')]
tail=tail.replace('    play();','''    unsigned reload=W(0xe000e014);
    W(0xe000e014)=0xffffff; T=0; W(0xe000e010)=5;
    play();
    W(0xe000e010)=0; W(0xe000e014)=reload; T=0;''')
(b/'run.c').write_text(head+Path('service.c').read_text()+tail)
