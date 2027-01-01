"""Reproduce the R177 PIO device changes from the pinned R163 input."""
import hashlib
from pathlib import Path
import sys
import tarfile

archive, output = map(Path, sys.argv[1:3])
assert hashlib.sha256(archive.read_bytes()).hexdigest() == "5796e2eb569bbfaaf5b4600d5a34984e2123928a8aa7d7933c5f80291557723d"
with tarfile.open(archive) as tf:
    for m in tf:
        if m.name.startswith("pio/") and m.isfile():
            tf.extract(m, output)
src = output / "pio/src"
device = src / "pio_usb_device.c"
if sys.argv[3:] == ["ON"]:
    # Hub control + interrupt, address zero and seven devices with control + IN + OUT.
    def patch(name, old, new):
        path = src / name
        text = path.read_text()
        assert old in text
        path.write_text(text.replace(old, new, 1))
    patch("pio_usb_configuration.h", "EP_POOL_CNT 32", "EP_POOL_CNT 24")
    patch("pio_usb_configuration.h", "EP_SIZE 64", "EP_SIZE 192")
    patch("usb_definitions.h", "(64 + 4)", "(192 + 4)")
    patch("usb_definitions.h", "uint8_t encoded_data_len", "uint16_t encoded_data_len")
    patch("pio_usb.c", "if (ep->has_transfer) {\n    return false;\n  }\n\n  ep->app_buf", """if (ep->has_transfer || (ep->is_tx && buflen > PIO_USB_EP_SIZE && ep->size > PIO_USB_EP_SIZE)) return false;
  if ((ep->attr & 3) == EP_ATTR_ISOCHRONOUS) ep->data_id = 0;
  ep->app_buf""")
    patch("pio_usb_host.c", "  pio_usb_bus_usb_transfer_arm_rx(pp, ep->buffer, ep->encoded_data_len);", """  if ((ep->attr & 3) == EP_ATTR_ISOCHRONOUS) {
    pio_usb_bus_usb_transfer(pp, ep->buffer, ep->encoded_data_len);
    end_transaction(pp);
    pio_usb_ll_transfer_continue(ep, xact_len);
    return 0;
  }
  pio_usb_bus_usb_transfer_arm_rx(pp, ep->buffer, ep->encoded_data_len);""")
    patch("pio_usb_host.c", "if (!root_idx) r112_sof(pp, sof_count);", "")
    patch("pio_usb_host.c", "r102_frame_done(start, time_us_32() - start);", "(void)start;")
    patch("pio_usb_host.c", '#include "iso.inc"', "")
    device.write_text("/* Native device only */")
    sys.exit(0)
s = device.read_text()
for statement in ("gpio_clr_mask(1<<3);", "gpio_set_mask(1 << 3);", "gpio_clr_mask(1<<4);"):
    assert statement in s
    s = s.replace(statement, "")
# A disconnected computer must never stop the USB host task.
s = s[:s.index("  uint32_t se0_time_us")] + """  static uint32_t since;
  static bool waiting, seen;
  bool reset=false;
  if(pio_usb_bus_get_line_state(rport)!=PORT_PIN_SE0){waiting=seen=false;return;}
  if(!waiting){waiting=true;since=time_us_32();return;}
  if(!seen && (uint32_t)(time_us_32()-since)>=1000){
    seen=true;
    {
""" + s[s.index("      memset(pio_usb_ep_pool"):]
device.write_text(s)
(src / "pio_usb_host.c").write_text("/* Native host only */")
