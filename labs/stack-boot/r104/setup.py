"""Insert the two service hooks into the pinned, already commissioned C console."""
from pathlib import Path
import subprocess
s=subprocess.check_output(['git','show','7abeff1:labs/probe-hub/bringup/main.c'],text=True)
def patch(old,new):
    global s
    assert s.count(old)==1
    s=s.replace(old,new)
patch('#define SUFFIX ""','#define SUFFIX " build=Halo104"')
patch('static void command(char *s, bool usb) {','''void service_init(void);
void service_end(void);
bool service_command(char*,char*,unsigned);
static void command(char *s, bool usb) {''')
patch('    char reply[144];','''    char reply[240];
    if (service_command(s,reply,sizeof reply)) {
        if (usb) stdio_put_string(reply,strlen(reply),false,false);
        else uart_write_blocking(uart0,(const uint8_t*)reply,strlen(reply));
        return;
    }''')
patch('    if (!strcmp(s, "update")) {','    if (!strcmp(s, "update")) {\n        service_end();')
patch('    if (rom || reboot) {','    if (rom || reboot) {\n        service_end();')
patch('    stdio_usb_init();','    service_init();\n    stdio_usb_init();')
Path('build/link.c').write_text(s)
patch('        watchdog_update();','        extern void service_tick(void);\n        service_tick();\n        watchdog_update();')
Path('build/alpha.c').write_text(s)
