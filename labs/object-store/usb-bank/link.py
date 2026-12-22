"""Generate an ELF size study beside the pinned baseline, only in the offline build."""
from pathlib import Path
import sys
a=Path(sys.argv[1])/'source/labs/apc-emulator'
dest=a/'usb-study'
dest.mkdir(exist_ok=True)
cmake=(a/'r105/CMakeLists.txt').read_text()
cmake=cmake.replace('../r101/main.cpp','combined.cpp').replace('R101_HOST=0','R101_HOST=1')
cmake=cmake.replace('pico_add_extra_outputs(apc_live)','')
base=(a/'performance/CMakeLists.txt').read_text()
cmake += 'target_link_libraries(apc_live PRIVATE hardware_dma hardware_pio tinyusb_host tinyusb_pico_pio_usb)\n'
cmake += base[base.index('# Use the R50'):base.index('pico_enable_stdio_usb')]
cmake += '''
if(USB_BANK)
  target_sources(apc_live PRIVATE "${STAGE}/ff.c" "${STAGE}/ffunicode.c")
  target_include_directories(apc_live PRIVATE "${STAGE}" "${LOADER}" ../r101/r99)
  target_compile_definitions(apc_live PRIVATE USB_BANK=1)
  if(ONLY_HALO)
    target_compile_definitions(apc_live PRIVATE HALO_ONLY=1)
  endif()
endif()
'''
(dest/'CMakeLists.txt').write_text(cmake)
(dest/'tusb_config.h').write_text('''#pragma once
#include "../../usb-descriptors/r50/tusb_config.h"
#ifdef USB_BANK
#define CFG_TUH_MSC 1
#define CFG_TUH_MSC_MAXLUN 1
#endif
''')
s=(a/'r101/main.cpp').read_text()
s=s.replace('#ifndef APC_R105','#if R101_HOST')
s=s.replace('#include "../r105/native.hpp"','#include "r96/pico.hpp"\n#ifdef USB_BANK\n#include "reader.hpp"\n#endif')
s=s.replace('#define APC_BUILD "R105"','#define APC_BUILD "LINK-ONLY"')
s=s.replace('  linkBus.begin();','  set_sys_clock_khz(120000, true);\n  linkBus.begin();')
s=s.replace('  player.init();','''  player.init();
#ifdef USB_BANK
  panel.m.attacks.bind(usb_bank::boot.published(),player.bank?&player.flash:nullptr);
#endif''')
s=s.replace('  alignas(16) static uint32_t music_stack','''#ifdef USB_BANK
  // Link study only. No playback during discovery and no replay of boot input.
  auto wait=[](){
    r96::poll();
    host.drain([](Origin,uint32_t){},[](const r96::Event&){});
    if(tud_mounted())serial();
    watchdog_update();
  };
  auto clock=[]()->uint32_t{return time_us_32()/1000u;};
  uint8_t selected=0;
  auto started=clock();
  while (host.hosting() && clock()-started<2800 && !selected) {
    wait();
    selected=usb_bank::fixtureAddress();
  }
  usb_bank::boot.load(selected,wait,clock);
#endif
  alignas(16) static uint32_t music_stack''')
assert s.count('usb_bank::')==3
(dest/'combined.cpp').write_text(s)
