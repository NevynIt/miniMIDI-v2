"""Instrument the pinned Studio sources in the private build tree."""
from pathlib import Path
import sys

d = Path(sys.argv[1])
x = d/'labs/usb-descriptors'
sd = d/'sd'
def edit(path, *pairs):
    text = path.read_text()
    for before, after in pairs:
        assert text.count(before) == 1, (path, before)
        text = text.replace(before, after)
    path.write_text(text)

edit(x/'firmware/CMakeLists.txt', ('pico_add_extra_outputs(mm_usb)', '''
include("${R146}/board.cmake")
pico_add_extra_outputs(mm_usb)'''))
edit(x/'engine/duet/engine.cmake', ('string(REPLACE "EXCLUDE_FILE', '''
# Keep synthesis and the USB isochronous path hot. Leave UI and control code in XIP.
set(hot "*native.cpp.o *rack.cpp.o *dcd_rp2040.c.o *audio_device.c.o *usbd.c.o *tusb_fifo.c.o")
string(REPLACE "EXCLUDE_FILE'''))
edit(x/'r88/selector.cpp', ('void boot() {', '''void boot() {
    if (watchdog_enable_caused_reboot()) reset_usb_boot(0,0);'''))
edit(x/'firmware/device.cpp',
     ('#include "profile.h"', '#include "profile.h"\n#include "api.hpp"'),
     ('    multicore_launch_core1_with_stack(', '    pi::paint(engineStack);\n    multicore_launch_core1_with_stack('),
     ('if (enabled || (mode', 'if (pi::running() || enabled || (mode'),
     ('            if (enabled & Recording) {', '''            static_assert(N==2 && block==64);
            if (!swapping && pi::running()) pi::mix(data);
            if (enabled & Recording) {'''),
     ('void quiet() {', 'void quiet() {\n    pi::panic();'),
     ('void command(const char* s) {', '''void command(const char* s) {
    if (pi::command(s)) return;'''),
     ('stats.midi[index]++;', 'stats.midi[index]++;\n        if (!echo && pi::packet(packet)) continue;'),
     ('lostMount = false;', 'lostMount = false;\n            pi::close();'),
     ('        auto t = now();\n        if (due(t, next)) {','''        pi::poll();
        auto t = now();
        if (due(t, next)) {'''))
edit(x/'pico-drive/disk.cpp',
     ('#include "tusb.h"', '#include "tusb.h"\n#include "api.hpp"'),
     ('void tud_msc_inquiry_cb(uint8_t,','uint8_t tud_msc_get_maxlun_cb(){return 2;}\nvoid tud_msc_inquiry_cb(uint8_t lun,'),
     ('memcpy(p, "Offline', 'memcpy(p, lun ? "PiZero SD       " : "Offline'),
     ('    if (ejected)', '''    if(lun) {
        if(lun==1 && pi::blocks())return true;
        tud_msc_set_sense(lun,SCSI_SENSE_NOT_READY,0x3a,0);
        return false;
    }
    if (ejected)'''),
     ('tud_msc_capacity_cb(uint8_t,','tud_msc_capacity_cb(uint8_t lun,'),
     ('*n = capacity();','*n = lun ? pi::blocks() : capacity();'),
     ('tud_msc_start_stop_cb(uint8_t,','tud_msc_start_stop_cb(uint8_t lun,'),
     ('    if (load)', '    if(lun){if(load && !start)pi::eject();return true;}\n    if (load)'),
     ('    if (lun || block', '''    if(lun==1 && !off && n==512 && pi::sector(block,out))return 512;
    if (lun || block'''))
edit(sd/'labs/dsp-vm/sampler/player.hpp',
     ('struct Player {', 'struct Player {'),
     ('alignas(4) uint8_t pcm[R12_PAGES * PageBytes];','uint8_t *pcm{};'),
     ('Voice voices[MaxVoices]{};', 'std::span<Voice> voices;'),
     ('MaxStarts = 128', 'MaxStarts = 8'),
     ('#pragma once', '#pragma once\n#include <span>'))
p = sd/'sd.c'
src = p.read_text()
p.write_text(src[:src.index('bool extra(')]+src[src.index('bool read_sd('):])
edit(sd/'labs/object-store/r138/pi/sd.hpp',
     ('++sectorReads;', '++sectorReads;\n      pi::betweenSectors();'),
     ('    watchdog_update();', '    r88::poll();'))
edit(x/'ensemble/dsp-vm/src/vm.cpp',('bool VM::execute(bool single)', '__attribute__((section(".time_critical.execute"))) bool VM::execute(bool single)'))
edit(x/'firmware/device.cpp', ('    setup_alarm(1);','    pi::measureAudio();\n    setup_alarm(1);'))
# Keep the existing Studio tagged transaction queue. Legacy USB console
# commands remain plain LF lines, including recovery.
edit(x/'firmware/device.cpp',
     ('if (pi::command(s)) return;', 'if (*s!=\'@\' && pi::command(s)) return;'),
     ('if (tagged && r88::command(s))', 'if (tagged && (pi::command(s) || r88::command(s)))'),
     ('bool studio::pauseEngine(bool paused) {', '''bool pi::parkAudio(bool paused) {
    put(park, paused);
    auto until = now() + 16000;
    while (bool(get(parked)) != paused && !due(now(), until))
        if (tud_task_event_ready()) tud_task_ext(0, false);
    if (bool(get(parked)) == paused) return true;
    put(park, 0);
    return false;
}
bool studio::pauseEngine(bool paused) {'''))
edit(x/'studio/perform.html', ('    <div id="covers">', Path('controls.html').read_text()+'    <div id="covers">'))
edit(x/'studio/console.js',
     ('  $("newTake").onclick', Path('controls.js').read_text()+'  $("newTake").onclick'),
     ('}, 2200);', '}, line === "open" ? 60000 : 2200);'),
     ('if (answer === "OK")', '''if (/^(health|bus|role |scope |share |open$|off$|unload$|play [0-9])/.test(line)) return resolve(answer);
        if (answer === "OK")'''))
edit(x/'ensemble/dsp-vm/src/rack.cpp',('void Rack::apply(', '__attribute__((section(".time_critical.apply"))) void Rack::apply('))
# The six Tide presets have at most five zones. Keep file helper buffers
# large enough for these paths and bound loading to the published bank.
edit(sd/'labs/mmedia/r134/adapter.hpp', ('Path = 1024','Path = 256'),
     ('Files = 24, Regions = 32, Image = 4608','Files = 8, Regions = 8, Image = 1280'))
# Core 1 already launches on engineStack. Make the two contiguous 4 KiB
# scratch banks a single main stack, returning 8 KiB to the heap.
edit(x/'firmware/CMakeLists.txt', ('PICO_CORE1_STACK_SIZE=4096','PICO_CORE1_STACK_SIZE=0'))
edit(x/'engine/duet/engine.cmake',
     ('"LENGTH = 248k"', '"LENGTH = 256k"'),
     ('string(REPLACE "0x20041000, LENGTH = 4k" "0x2003e000, LENGTH = 8k"', '''
string(REPLACE "0x20040000, LENGTH = 4k" "0x20040000, LENGTH = 0k" layout "${layout}")
string(REPLACE "0x20041000, LENGTH = 4k" "0x20040000, LENGTH = 8k"'''))
edit(x/'firmware/device.cpp',
     ('depth = 3, reset', 'depth = 8, reset'))
edit(x/'firmware/device.cpp',
     ('    tusb_init();', '    tud_init(0);'),
     ('    r88::boot();', '    r88::boot();\n    set_sys_clock_khz(120000,true);'),
     ('if (!echo && pi::packet(packet))', 'if (!echo && (pi::nativePanel(packet) || pi::packet(packet)))'),
     ('            pi::close();','            pi::disconnectPanel();\n            pi::close();'),
     ('bool pi::parkAudio(bool paused) {','''void pi::key(unsigned index,const uint8_t *p){
    if (!get(engineReady))return;
    if (!(get(control.patch)&1))patch(1,1);
    route_packet(index,p);
}
void pi::stopMusic(){duet::close();quiet();}
bool pi::parkAudio(bool paused) {'''))
edit(x/'firmware/tusb_config.h', ('#define CFG_TUD_ENDPOINT0_SIZE 64','''#define CFG_TUD_ENDPOINT0_SIZE 64
#define CFG_TUH_ENABLED 1
#define CFG_TUH_RPI_PIO_USB 1
#define CFG_TUH_MAX_SPEED OPT_MODE_FULL_SPEED
#define CFG_TUH_DEVICE_MAX 2
#define CFG_TUH_HUB 1
#define CFG_TUH_ENUMERATION_BUFSIZE 768
#define CFG_TUH_TASK_QUEUE_SZ 16
#define CFG_TUH_INTERFACE_MAX 8
'''))
edit(d/'pio/src/pio_usb_configuration.h', ('PIO_USB_EP_POOL_CNT 32','PIO_USB_EP_POOL_CNT 12'))
edit(x/'firmware/device.cpp', ('            if (enabled & Recording) {','''            if (pi::muted()) memset(data,0,sizeof data);
            if (enabled & Recording) {'''))
edit(d/'pio/src/pio_usb.c',
     ('__no_inline_not_in_flash_func(initialize_host_programs)', 'initialize_host_programs'),
     ('__no_inline_not_in_flash_func(pio_usb_ll_encode_tx_data)',
      '__attribute__((noinline,noclone,optimize("Os"))) pio_usb_ll_encode_tx_data'))
