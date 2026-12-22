"""Bind the pinned R120 DMA, recovery and identity shell to our quartet."""
from pathlib import Path
root=Path('build')
s=(root/'build-r119/labs/audio-buffers/r120/panel.cpp').read_text()
def splice(start,end,text):
    global s
    a=s.index(start)
    s=s[:a]+text+s[s.index(end,a):]
splice('#include "fixture.hpp"','#include "hardware/uart.h"', '''#include "commands.hpp"
#include "pico/rand.h"
#include "hardware/structs/io_bank0.h"
''')
splice('#if R120_ROLE == 0','namespace {','''#if R120_ROLE == 0
#include "bus.hpp"
static halo::Bus linkD;
static quartet::Leader station;
static bool reportPending;
#elif R120_ROLE == 1
static quartet::Side<r119::Bravo> station;
#elif R120_ROLE == 2
static quartet::Side<r119::Charlie> station;
#endif
static uint32_t generation;
''')
s=s.replace('static fixture::Station<Here> station;', '')
s=s.replace('    load.end();','''    reportPending=false;
    station.panic();
    if (linkD.status!=halo::Bus::Idle) {
        i2c_deinit(i2c1);
        gpio_init(2); gpio_init(3);
        linkD.status=halo::Bus::Idle;
    }''',1)
s=s.replace('station.rejects','station.bad')
splice('    for (unsigned i = 0; i < (Here','    send(usb, "end',r'''    send(usb,"gen=%lu work=%lu revision=%lu\n",generation,station.work,station.plan.revision);
#if R120_ROLE == 0
    send(usb,"dry=%08lx bypass=%lu soloBlocks=%lu,%lu,%lu,%lu soloPeaks=%lu,%lu,%lu,%lu\n",
        station.dryHash,station.dryBlocks,station.soloCount[1],station.soloCount[2],
        station.soloCount[3],station.soloCount[4],station.soloPeak[1],station.soloPeak[2],
        station.soloPeak[3],station.soloPeak[4]);
    char reply[256];
    send(usb,"%s\n",quartet::command(station,"state",reply,sizeof reply));
#endif
''')
splice('    // Never print','    if (!strcmp(s, "id"))',r'''    if(bus.running()){
#if R120_ROLE == 0
        if(usb){
            // Drain one UI read after DMA service. Panic remains immediate.
            if(!strcmp(s,"state")){reportPending=true;return;}
            char reply[256];
            send(true,"%s\n",quartet::command(station,s,reply,sizeof reply));
        }
#endif
        return;
    }
''')
s=s.replace('fixture=R120 role=%c ready=%u','fixture=R144 role=%c ready=%u gen=%lu').replace('Letter, unsigned(ready));','Letter, unsigned(ready), generation);')
s=s.replace('R120 %c run','R144 %c run')
splice('        uint32_t run, n;', '        take = run;',r'''        uint32_t run,n;
        r117::Boots boot{};
        if(!number(s,run)||run<=take||!quartet::arg(s,n)||n<1000||n>MaxBlocks||
           !quartet::arg(s,boot.id[0])||!quartet::arg(s,boot.id[1])||
           !quartet::arg(s,boot.id[2])||*s||!boot.id[0]||!boot.id[1]||!boot.id[2]||
           boot.id[R120_ROLE]!=generation)return send(usb,"ERR arm\n");
        station.begin(run,boot);
#if R120_ROLE==0
        linkD.begin();
#endif
''')
s=s.replace('    watchdog_enable(2500, true);','''    if(watchdog_enable_caused_reboot())reset_usb_boot(0,0);
    watchdog_enable(2500, true);
    generation=get_rand_32();
    if(!generation)generation=1;''')
s=s.replace('station.step(k, a, b, c, tx);','station.step(k, a, b, c, *tx);')
splice('#if R120_ROLE == 0\n            if (bus.running())','        if (uart_is_readable',r'''            if(!bus.running())finish();
#if R120_ROLE == 0
            else if(linkD.busy()){
                auto status=linkD.poll();
                if(!linkD.busy())station.complete(status==halo::Bus::Done?linkD.rx:halo::Packet{});
            }else if(station.nextMail())linkD.start(station.mail);
#endif
        }
''')
s=s.replace("            bus.poll(", """            const auto prior=bus.timing.blocks;
            bus.poll(""").replace("            if(!bus.running())finish();", r"""#if R120_ROLE == 0
            if(reportPending && prior!=bus.timing.blocks){
                reportPending=false;
                char reply[256];
                send(true,"%s\n",quartet::command(station,"state",reply,sizeof reply));
            }
#else
            (void)prior;
#endif
            if(!bus.running())finish();""")
s=s.replace('char line[64]', 'char line[96]')
s=s.replace("bus.init();","bus.init(Here==Role::A);")
s=s.replace('    if(bus.running()){',r'''    if(!strcmp(s,"panel")){
        unsigned oe=0;
        for(unsigned pin=2;pin<=22;pin++)
            if(io_bank0_hw->io[pin].status&IO_BANK0_GPIO0_STATUS_OETOPAD_BITS)oe|=1u<<pin;
        return send(usb,"R144 %c gen=%lu run=%lu running=%u oe=%x\n",Letter,generation,take,unsigned(bus.running()),oe);
    }
    if(bus.running()){''')
assert 'load.'  not in s
(root/'station.cpp').write_text(s)
d=Path('../r104/endpoints.cpp').read_text()
assert d.count('tx=compose(rx,generation);')==1
(root/'delta.cpp').write_text('#include "mail.hpp"\n'+d.replace('tx=compose(rx,generation);','tx=quartet::delta(rx,generation);'))
