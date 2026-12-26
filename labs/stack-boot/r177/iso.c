// Compile the SDK host driver here so the foreground can check EPX ownership.
// TinyUSB keeps its 64-byte asynchronous slots for hubs and bulk MIDI.
#include "portable/raspberrypi/rp2040/hcd_rp2040.c"
#include "hardware/timer.h"
enum { ISO_OFFSET = 2048 };
_Static_assert(ISO_OFFSET + 1024 <= USB_DPRAM_MAX, "ISO scratch");
_Static_assert(offsetof(usb_host_dpram_t, epx_data) + 64 * (PICO_USB_HOST_INTERRUPT_ENDPOINTS + 2) <=
                   ISO_OFFSET,
               "overlap");

int audio_sof(void) {
    if (!(usb_hw->intr & USB_INTR_HOST_SOF_BITS))
        return -1;
    return usb_hw->sof_rd;
}

// Called immediately following an observed SOF, only by the USB task owner.
// One single-buffer DATA0 packet. Do not mask timers or touch other buffer bits.
int audio_iso(uint8_t addr, uint8_t ep, uint8_t* data, unsigned len, uint32_t deadline) {
    if (!len || len > 1023)
        return -1;
    bool in = ep & 128;
    volatile uint8_t* mem = (volatile uint8_t*)usbh_dpram + ISO_OFFSET;
    if (!in)
        for (unsigned i = 0; i < len; ++i)
            mem[i] = data[i];
    irq_set_enabled(USBCTRL_IRQ, false);
    if (epx.active || usb_hw->ints || (int32_t)(deadline - time_us_32()) < (int32_t)((len * 4) / 5 + 20)) {
        irq_set_enabled(USBCTRL_IRQ, true);
        return -2;
    }
    uint32_t ctrl = usbh_dpram->epx_ctrl, prev = usb_hw->dev_addr_ctrl;
    usbh_dpram->epx_ctrl = EP_CTRL_ENABLE_BITS | EP_CTRL_INTERRUPT_PER_BUFFER |
                           (TUSB_XFER_ISOCHRONOUS << EP_CTRL_BUFFER_TYPE_LSB) | ISO_OFFSET;
    usb_hw->dev_addr_ctrl = addr | ((ep & 15) << USB_ADDR_ENDP_ENDPOINT_LSB);
    uint32_t buf = len | USB_BUF_CTRL_LAST | (in ? 0 : USB_BUF_CTRL_FULL);
    usbh_dpram->epx_buf_ctrl = buf;
    busy_wait_at_least_cycles(12);
    usbh_dpram->epx_buf_ctrl = buf | USB_BUF_CTRL_AVAIL;
    uint32_t flags = SIE_CTRL_BASE | (in ? USB_SIE_CTRL_RECEIVE_DATA_BITS : USB_SIE_CTRL_SEND_DATA_BITS);
    usb_hw->sie_ctrl = flags;
    busy_wait_at_least_cycles(12);
    usb_hw->sie_ctrl = flags | USB_SIE_CTRL_START_TRANS_BITS;
    uint32_t errors = USB_SIE_STATUS_RX_TIMEOUT_BITS | USB_SIE_STATUS_DATA_SEQ_ERROR_BITS |
                      USB_SIE_STATUS_STALL_REC_BITS | USB_SIE_STATUS_RX_OVERFLOW_BITS |
                      USB_SIE_STATUS_CRC_ERROR_BITS | USB_SIE_STATUS_BIT_STUFF_ERROR_BITS;
    while (!(usb_hw->sie_status & (errors | USB_SIE_STATUS_TRANS_COMPLETE_BITS)) &&
           (int32_t)(deadline - time_us_32()) > 0)
        tight_loop_contents();
    uint32_t status = usb_hw->sie_status;
    int n = -1;
    if ((status & USB_SIE_STATUS_TRANS_COMPLETE_BITS) && !(status & errors)) {
        unsigned bytes = usbh_dpram->epx_buf_ctrl & USB_BUF_CTRL_LEN_MASK;
        if (bytes <= len && (!in || (usbh_dpram->epx_buf_ctrl & USB_BUF_CTRL_FULL)))
            n = in ? (int)bytes : (int)len;
    } else {
        usb_hw->sie_ctrl = SIE_CTRL_BASE | USB_SIE_CTRL_STOP_TRANS_BITS;
        busy_wait_at_least_cycles(24);
    }
    usb_hw->sie_ctrl = SIE_CTRL_BASE;
    usbh_dpram->epx_buf_ctrl = 0;
    usb_hw_clear->buf_status = 1;
    usb_hw_clear->sie_status = errors | USB_SIE_STATUS_TRANS_COMPLETE_BITS;
    usbh_dpram->epx_ctrl = ctrl;
    usb_hw->dev_addr_ctrl = prev;
    irq_set_enabled(USBCTRL_IRQ, true);
    if (in)
        for (int i = 0; i < n; ++i)
            data[i] = mem[i];
    return n;
}
