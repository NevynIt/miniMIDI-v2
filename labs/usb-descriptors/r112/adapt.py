"""Private vendor copy only. Pin the version before applying. No TinyUSB API changes."""
from pathlib import Path
import sys
def patch(root):
    root=Path(root)/'src'
    for name in ['pio_usb_ll.h','pio_usb.c','pio_usb_host.c']:
        f=root/name
        text=f.read_text()
        if 'R112_PATCHED' in text: continue
        def change(old,new,n=1):
            nonlocal text
            assert text.count(old)==n,(name,old)
            text=text.replace(old,new)
        if name=='pio_usb_ll.h':
            if 'usb_rx_buffer[128]' in text:
                change('usb_rx_buffer[128]','usb_rx_buffer[220]')
            change('uint8_t pio_usb_ll_encode_tx_data','uint16_t pio_usb_ll_encode_tx_data')
        elif name=='pio_usb.c':
            # 196 bytes of sync, PID, PCM and CRC yield up to 458 encoded bytes.
            change('uint8_t __no_inline_not_in_flash_func(pio_usb_ll_encode_tx_data)',
                   'uint16_t __no_inline_not_in_flash_func(pio_usb_ll_encode_tx_data)')
            change('uint8_t byte_idx = bit_idx >> 2;', 'uint16_t byte_idx = bit_idx >> 2;',2)
            if 'else if (handshake == 0)' not in text:
                change('} else if (handshake == USB_PID_NAK) {','''} else if (!handshake) {
        return idx >= 4 && idx <= rx_buf_len && crc_match ? idx - 4 : -1;
      } else if (handshake == USB_PID_NAK) {''')
        else:
            change('void __not_in_flash_func(pio_usb_host_frame)(void) {','''static void park_receiver(const pio_port_t *pp);
#include "iso.inc"
void __not_in_flash_func(pio_usb_host_frame)(void) {''')
            change('pio_usb_bus_usb_transfer(pp, sof_packet_encoded, sof_packet_encoded_len);','''pio_usb_bus_usb_transfer(pp, sof_packet_encoded, sof_packet_encoded_len);
      if (!root_idx) r112_sof(pp, sof_count);''')
            change('  pio_usb_host_frame();','''  extern void r102_frame_done(uint32_t, uint32_t);
  const uint32_t start = time_us_32();
  pio_usb_host_frame();
  r102_frame_done(start, time_us_32() - start);''')
        f.write_text('// R112_PATCHED\n'+text)
if __name__=='__main__': patch(sys.argv[1])
