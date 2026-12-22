from pathlib import Path
import subprocess
def base(name):
    return subprocess.check_output(['git','show','7abeff1:labs/probe-hub/bringup/'+name],text=True)
s=base('main.c').replace('#define SUFFIX ""','#define SUFFIX " build=Reed137"')
s=s.replace('    char reply[144];','''    extern bool extra(const char*,char*,size_t);
    static char reply[1200];
    if(usb && extra(s,reply,sizeof reply)){
        stdio_put_string(reply,strlen(reply),false,false);
        return;
    }''')
s='#include "tusb.h"\nvoid service_tick(void);\nvoid close_sd(void);\n'+s
s=s.replace('    stdio_usb_init();','    tusb_init();\n    stdio_usb_init();')
s=s.replace('        watchdog_update();','        service_tick();\n        watchdog_update();')
s=s.replace('    if (rom || reboot) {','    if (rom || reboot) {\n        close_sd();')
Path('build/link.c').write_text(s)
Path('build/steps.h').write_text('static const uint32_t steps[128]={'+','.join(
    str(round(440*2**((k-69)/12)*2**32/48000)) for k in range(128))+'};\n')
