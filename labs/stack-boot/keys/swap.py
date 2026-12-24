"""Generate native-device / PIO-host variant after keys.py."""
from pathlib import Path
import shutil
b=Path('build/rp')
orig=Path('../app/build/rp')
def replace(p,old,new):
 p=Path(p);s=p.read_text();assert old in s,old;p.write_text(s.replace(old,new))
def span(p,start,end,new):
 s=p.read_text();i=s.index(start);p.write_text(s[:i]+new+s[s.index(end,i):])
for path in ['build/pio/src/pio_usb_host.c','build/pio/src/pio_usb_device.c','build/tiny/src/portable/raspberrypi/rp2040/hcd_rp2040.c']:
 shutil.copyfile(orig/path,b/path)
replace(b/'tusb_config.h','CFG_TUD_RPI_PIO_USB','CFG_TUH_RPI_PIO_USB')
replace(b/'fake.hpp','2 - port ==','port + 1 ==')
rp=b/'rp.cpp'
replace(rp,'#include "output.inc"','')
replace(rp,'running = tusb_init(1','running = tusb_init(0')
src=(orig/'rp.cpp').read_text()
span(rp,'    tusb_rhport_init_t root{TUSB_ROLE_HOST','    return host ?',src[src.index('    // The host program'):src.index('    return host ?')])
replace(rp,'iso.addr = a;', 'iso.endpoint=cardEP; iso.addr = a;')
replace(rp,'iso.limit = ms + 4;', 'iso.limit = 0;')
replace(rp,'iso.lease = time_us_32() + 100000 + ms * 1000;', 'iso.lease = 0;')
replace(b/'device.cpp','miniMIDI Lua','miniMIDI Native Lua')
replace(b/'device.cpp','0x77, 0x01','0x79, 0x01')
replace('main.cpp','    pio_usb_device_task();','')
replace('main.cpp','  // Service the fixed-pullup port before starting downstream enumeration.', '  // Give native USB a head start. No computer required.')
a=b/'auto.hpp'
replace(a,'extern "C" volatile unsigned phone_stage;','')
replace(a,'extern "C" void ws_slot();','')
replace(a,'  ws_slot();','')
span(a,'(now/1000)%2400>=2050','crossing::light(head.phase','(now/1000)%2400>=2050 && tud_mounted() ? 0x060006u : ')
i=b/'build/inputs/r112/iso.inc'
replace(i.with_suffix('.h'),'unsigned addr, mode','unsigned endpoint, addr, mode')
span(i,'    if ((int32_t)(now-iso.lease)','    if (!iso.frames)', '')
span(i,'            if (iso.start==1)', '                unsigned read=', '            {\n')
replace(i,'                    iso.muted=1;', '                    // Send silence for this frame and resume when refilled.')
replace(i,'USB_PID_OUT,iso.addr,3','USB_PID_OUT,iso.addr,iso.endpoint')
span(i,'    if (iso.mode&2)', '    unsigned cost=', '')
span(i,'    for (unsigned ch=0;', '}\nvoid publish', '')
replace(i,'silence, marker[2], audio','silence, audio')
replace('main.cpp','Crossing Keys Lua','Native Lua / PIO host')
replace('main.cpp','#include "../../phone.hpp"','#define NATIVE_PHONE 1\n#include "../../phone.hpp"')
