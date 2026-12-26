from pathlib import Path
import shutil
w=Path('build/work')
shutil.copytree('build/app',w,dirs_exist_ok=True)
rp=w/'build/rp'
h=rp/'build/inputs'
def change(f,a,b):
 s=f.read_text()
 assert a in s,a
 f.write_text(s.replace(a,b))
def span(f,a,b,t):
 s=f.read_text()
 f.write_text(s[:s.index(a)]+t+s[s.index(b,s.index(a)):])
(w/'fw').mkdir(exist_ok=True)
(w/'fw/data.inc').write_text(','.join(map(str,(w/'inputs/common/reference/Crossing.mmp').read_bytes())))
shutil.copy(h/'r9_weact.h',rp/'ws177.h')
change(rp/'ws177.h','PICO_RP2350A 0','PICO_RP2350A 1')
change(rp/'ws177.h','16 *','2 *')
change(rp/'adapter.cmake','r9_weact','ws177')
change(rp/'adapter.cmake','PIO_USB_RX_BUFFER_SIZE=220','PIO_USB_RX_BUFFER_SIZE=220 PIO_USB_DP_PIN_DEFAULT=12')
change(rp/'ports.hpp','"WeAct-RP2350B", 520, 16, 144, 16, 32, 2, 10','"Waveshare-34641", 520, 2, 144, 12, 0, 2, 6')
change(rp/'ports.hpp','return {pins(b.sck, 4)','return {pins(4, 4)')
change(rp/'ports.hpp','b == WeAct ? proven : 0','0u')
cfg=rp/'tusb_config.h'
change(cfg,'CFG_TUH_RPI_PIO_USB 1','CFG_TUD_RPI_PIO_USB 1')
change(cfg,'CFG_TUD_MSC 1','CFG_TUD_MSC 0')
change(cfg,'CFG_TUD_AUDIO 1','CFG_TUD_AUDIO 0')
f=rp/'device.cpp'
span(f,'#define INTERFACES','TUD_MIDI_DESC_HEAD','#define INTERFACES TUD_CDC_DESCRIPTOR(0,0,0x81,8,2,0x82,64), ')
change(f,'HEAD(5','HEAD(2')
change(f,', TUD_MSC_DESCRIPTOR(7, 0, 5, 0x85, 64)','')
change(f,'DESCRIPTOR(1, 8','DESCRIPTOR(1, 4')
change(f,'0x66, 0x01','0x77, 0x01')
change(f,'Crossing R166','Crossing WS177')
f.write_text(f.read_text().split('extern "C" bool tud_audio')[0])
f=rp/'rp.cpp'
span(f,'static void nativeReset','static void connect','''static void nativeReset(void*) {owner->sendPCM=owner->receivePCM=false;}
static bool pull(void*,Frame,unsigned n,int16_t*d){memset(d,0,n*4);return true;}
static bool push(void*,Frame,unsigned,const int16_t*){return true;}
''')
span(f,'extern "C" bool tud_audio','// Publish only','')
change(f,'    tud_audio_clear_ep_out_ff();','    receivePCM=false;')
change(f,'running = tusb_init(0, &root);','running = tusb_init(1, &root);')
span(f,'    // The host program','    return host ?', '''    tusb_rhport_init_t root{TUSB_ROLE_HOST,TUSB_SPEED_FULL};
    host=tusb_init(0,&root);
''')
change(f,'  if (!running)\n    return Code::Absent;', '  if(s==Card)return Code::Unsupported;\n  if (!running)return Code::Absent;')
change(f,'#include "reader.h"','#include "reader.h"\n#include "output.inc"')
change(rp/'fake.hpp','port + 1 == cfg->role','2 - port == cfg->role')
for name in ['output.inc','auto.hpp']:
 shutil.copy(name,rp/name)
change(w/'main.cpp','#include "console.hpp"','#include "console.hpp"\n#include "auto.hpp"')
change(w/'main.cpp','  char line[96];','  beginBoard(rig);\n  char line[96];')
change(w/'main.cpp','    rig.poll();','    rig.poll();serviceBoard(rig);')
change(w/'rig.hpp','r.last = r.p.receive','if(k==103&&e.a==93&&(e.status&240)==144&&e.b){if(r.p.graph.muted()){r.resume();r.p.enabled=true;}else r.panic();return true;}\n                r.last = r.p.receive')
f=rp/'build/tiny/src/portable/raspberrypi/rp2040/hcd_rp2040.c'
s=Path('iso.c').read_text()
s=s[s.index('#include "hardware/timer.h"'):].replace('PICO_USB_HOST_INTERRUPT_ENDPOINTS','USB_HOST_INTERRUPT_ENDPOINTS').replace('epx.active','epx->state == EPSTATE_ACTIVE').replace('SIE_CTRL_BASE','(usb_hw->sie_ctrl & SIE_CTRL_BASE_MASK)')
f.write_text(f.read_text()+'\n#if !CFG_TUH_RPI_PIO_USB\n'+s.replace('irq_set_enabled(USBCTRL_IRQ, true);','')+'\n#endif\n')
f=rp/'build/pio/src/pio_usb_device.c'
change(f,'gpio_clr_mask(1<<4);','')
change(f,'while (pio_usb_bus_get_line_state(rport) == PORT_PIN_SE0) {','while (se0_time_us < 16 && pio_usb_bus_get_line_state(rport) == PORT_PIN_SE0) {')
f=rp/'build/tiny/src/portable/raspberrypi/rp2040/hcd_rp2040.c'
change(f,'#define RHPORT_NATIVE 0','#define RHPORT_NATIVE 0\n extern void ws_slot(void);')
change(f,'      epx_save_context(epx);\n      epx_switch_ep(next_ep);','      epx_save_context(epx);\n      ws_slot();\n      epx_switch_ep(next_ep);')
change(w/'main.cpp','    rig.poll();','    pio_usb_device_task();\n    rig.poll();')
change(w/'main.cpp','#include "tusb.h"','#include "tusb.h"\n#include "pio_usb.h"')
change(w/'rig.hpp','if(k==103&&e.a==93&&(e.status&240)==144&&e.b){if(r.p.graph.muted()){r.resume();r.p.enabled=true;}else r.panic();return true;}','if(k==103&&e.a==93){if((e.status&240)==144&&e.b)r.toggle=true;return true;}')
change(w/'rig.hpp','bool dinActive{}','bool toggle{}; bool dinActive{}')
f=rp/'build/pio/src/pio_usb_device.c'
span(f,'  uint32_t se0_time_us','      memset(pio_usb_ep_pool','''  static uint32_t since;
  static bool waiting, seen;
  bool reset=false;
  if(pio_usb_bus_get_line_state(rport)!=PORT_PIN_SE0){waiting=seen=false;return;}
  if(!waiting){waiting=true;since=time_us_32();return;}
  if(!seen && (uint32_t)(time_us_32()-since)>=1000){
    seen=true;
    {
''')
span(w/'sim.hpp','inline void pcOpen','struct Session','inline void pcOpen(){}\n')
change(w/'sim.hpp','    rig.io.sendPCM = true;','')
change(w/'sim.hpp','native bytes','PIO audio bytes (MIDI only)')
(rp/'build/pio/src/pio_usb_host.c').write_text('/* Native host only */')
for name in ['ff.c','ff.h','ffconf.h','diskio.h']:
 shutil.copy('/opt/pico-sdk/lib/tinyusb/lib/fatfs/source/'+name,rp/name)
change(rp/'ffconf.h','FF_USE_LFN\t\t1','FF_USE_LFN\t\t0')
shutil.copy('stick.hpp',rp/'stick.hpp')
change(w/'CMakeLists.txt','add_executable(crossing main.cpp)','add_executable(crossing main.cpp build/rp/ff.c)')
change(w/'rig.hpp','bool toggle{}','bool writeSong{}; bool toggle{}')
change(w/'rig.hpp','if(k==103&&e.a==93)','if(k==103&&e.a==91&&r.p.graph.muted()){if(e.status==144&&e.b)r.writeSong=true;return true;} if(k==103&&e.a==93)')
shutil.copy('scheduler.hpp',rp/'scheduler.hpp')
change(rp/'ws177.h','WeAct RP2350B, QFN80','Waveshare RP2350-USB-C, SKU 34641')
change(rp/'ports.hpp','unsigned proven = 0','unsigned = 0')
change(rp/'build/pio/src/pio_usb_device.c','gpio_clr_mask(1<<3);','')
change(rp/'build/pio/src/pio_usb_device.c','gpio_set_mask(1 << 3);','')
span(w/'console.hpp','    if (sscanf(s, "arm %u"','    if (sscanf(s, "map %u %u"','')
change(w/'emulate.py','b=Path("build")/(("boot-" if alt else "")+sys.argv[1])','b=Path("fw")')
change(w/'emulate.py',"sys.argv[1]=='r9_weact'","sys.argv[1]=='ws177'")
f=rp/'rp.cpp'
span(f,'  if (key == ids.sd','  auto s = devices.get(key);','  if(key==ids.sd)return Code::Unsupported;\n')
span(f,'  if (s == Card) {\n    char buf','  if (result != Code::Ok)\n    disable','')
span(f,'  if (s == Card) {\n    card.clear();','  for (unsigned j = 0; j < NUM_BANK0_GPIOS','')
change(rp/'adapter.cmake','    target_sources(${target} PRIVATE "${b}/external.c")','    # reserved SD only')
change(w/'sim.hpp','native second APC','PIO second APC')
# The bare CPU harness has no SDK hardware spinlocks. Run application constructors only.
change(w/'emulate.py',"if f.startswith('_GLOBAL__sub_I_'): call(f)","if f.startswith(('_GLOBAL__sub_I_disk_status','_GLOBAL__sub_I__ZN11mm159_fixed')): call(f)")
