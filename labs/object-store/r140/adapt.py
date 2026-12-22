"""Specialize the R103 SRAM probe and pinned drivers in a private directory."""
from pathlib import Path
import sys
b=Path(sys.argv[1])
mode=sys.argv[2]
labs=b/'labs'
sys.path.insert(0,str(labs/'dsp-vm/r133'))
import msc
msc.protect(b/'tiny/src/class/msc/msc_host.c')
# R112 burst path. No ISO hook, endpoint or audio device class.
if mode not in ('save','prepare','base'):
    f=b/'ffconf.h'
    f.write_text(f.read_text().replace('FF_FS_READONLY\t0','FF_FS_READONLY\t1'))
s=(labs/'object-store/r103/hub/panel.cpp').read_text()
s=s[:s.index('#if defined(MODE_scan)')]+'''
#include "drive.hpp"
#if defined(MODE_prepare) || defined(MODE_player) || defined(MODE_library) || defined(MODE_base)
#include "player.hpp"
#else
#include "files.hpp"
#endif
'''+s[s.index('static void leave'):]
s=s.replace('120000, true','144000, true').replace('90000','570000').replace('USB103','USB140')
s=s.replace(' && PICO_NO_FLASH','').replace('text[320]','text[900]')
s=s.replace('++configs;', '''++configs;
  uint16_t vendor=0, product=0;
  tuh_vid_pid_get(a,&vendor,&product);
  tuh_bus_info_t bus{};
  tuh_bus_info_get(a,&bus);
  say("TREE port=%u vid=%04x pid=%04x",bus.hub_port,vendor,product);''')
s=s.replace('static void pump()', 'static volatile unsigned frames,cost,high;\nstatic void pump()').replace('say("HOST configs', 'say("FRAMES n=%u cost=%u high=%u mhz=%u",frames,cost,high,unsigned(clock_get_hz(clk_sys)/1000000));\n  say("HOST configs')
(b/'panel.cpp').write_text(s)
import subprocess
subprocess.run([sys.executable,labs/'usb-descriptors/r112/adapt.py',b/'ada'],check=True)
f=b/'ada/src/pio_usb_host.c'
f.write_text(f.read_text().replace('#include "iso.inc"', '').replace('if (!root_idx) r112_sof(pp, sof_count);',''))
if mode in ('prepare','player','library','base'):
    (b/'target.h').write_text('#pragma once\n#define BANK_ID 0xA140\n#define BANK_DIR "M142A140"\n')
    # Reuse R139's bank fence, cache capacity and pitch precomputation.
    text=(labs/'mmedia/r139/adapt.py').read_text()
    exec(text[text.index('# R134 can'):],dict(b=b,base=labs/'object-store/r138'))
    text=(labs/'mmedia/r139/player.cpp').read_text()
    def section(start,end):
        return text[text.index(start):text.index(end,text.index(start))]
    # Keep USB, disk and the loader on core 0. Core 1 runs the score clock.
    parts=[section('files::Store vol;', 'extern "C" uint32_t'),
           section('struct Run {','#if PREPARE'),
           section('void drain();','void begin()'),
           section('bool verify()', '#if PREPARE'),
           section('// Browse locally.', 'void loader()'),
           section('unsigned workerUsed()', 'void score(')]
    data=''.join(parts)
    data=data.replace('steps++ < 50000','steps++ < 3000 && !library[0][0]')
    (b/'score139.inc').write_text(data)
    worker=section('    unsigned t = now();\n    auto io = program', '  }\n}')
    (b/'loader.inc').write_text(worker)
    # Native USB control for score trials frees the probe for Bravo.
    s=s.replace('uart_puts(uart0, text);','''if (tud_cdc_connected()) {
    tud_cdc_write_str(text); tud_cdc_write_char('\\n'); tud_cdc_write_flush();
  }
  uart_puts(uart0, text);''')
    s=s.replace('if (j || !line[0]', 'if (!line[0]')
    s=s.replace('static void leave(bool rom = false) {','''static void leave(bool rom = false) {
  for(unsigned i=0;i<60;i++){tud_task_ext(0,false);sleep_ms(1);}''')
    (b/'panel.cpp').write_text(s)
    if mode=='library':
        # The additional private audition follows a mapped zone instead of
        # assuming that a SoundFont contains the Tide score's first key.
        inc=b/'score139.inc'
        data=inc.read_text().replace('if (scripted)\n    r142::tick','''if (program==6) {
    if (!run.ms) stage.note(localKey,localVelocity);
    if (run.ms==300) stage.sustain(true);
    if (run.ms==1100) stage.off(localKey);
    if (run.ms==2000) stage.sustain(false);
    if (run.ms==3880) stage.panic();
  } else if (scripted)
    r142::tick''')
        assert 'stage.note(localKey' in data
        inc.write_text('unsigned localKey,localVelocity;\n'+data)
