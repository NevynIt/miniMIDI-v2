"""Compare the ISO fast path to the vendor bit loop, widened for 192-byte PCM."""
import subprocess,tempfile
from pathlib import Path
src=Path('build/r112/Pico-PIO-USB/src/pio_usb.c').read_text()
fn=src[src.index('uint16_t __no_inline_not_in_flash_func(pio_usb_ll_encode_tx_data)'):src.index('static inline __force_inline void prepare_tx_data')]
with tempfile.TemporaryDirectory() as td:
    dest=Path(td)/'test'
    source='''#include "nrzi.h"
#include <assert.h>
#include <string.h>
#define __no_inline_not_in_flash_func(name) name
enum { PIO_USB_TX_ENCODED_DATA_SE0, PIO_USB_TX_ENCODED_DATA_K,
       PIO_USB_TX_ENCODED_DATA_COMP, PIO_USB_TX_ENCODED_DATA_J };
'''+fn+'''
int main(void){
    init_nrzi();
    unsigned seed=53125;
    for(unsigned n=0;n<20000;n++){
        uint8_t in[196],fast[464]={0},slow[464]={0};
        for(unsigned i=0;i<196;i++){
            seed=1664525u*seed+1013904223u;
            in[i]=n<256?n:seed>>24;
        }
        unsigned len=encode_audio(in,196,fast);
        assert(len<=sizeof fast && len==pio_usb_ll_encode_tx_data(in,196,slow));
        assert(!memcmp(fast,slow,len));
    }
}
'''
    subprocess.run(['cc','-Ir112','-O2','-Wall','-Werror','-x','c','-','-o',dest],input=source.encode(),check=True)
    subprocess.run([dest],check=True)
print('20,000 packets byte-identical to widened b186e36')
