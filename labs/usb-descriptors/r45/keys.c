// Included alongside R19 ISO in the private RP2040 HCD. One bounded full-speed
// bulk poll. Restore EPX before Studio MIDI, ISO or LED traffic. No asynchronous
// transfer remains pending when the keyboard has nothing for us.
static unsigned key_pid;
int key_poll(uint8_t addr, uint8_t* dst, uint32_t* arrival) {
    const uint32_t errors = USB_SIE_STATUS_RX_TIMEOUT_BITS | USB_SIE_STATUS_DATA_SEQ_ERROR_BITS |
                            USB_SIE_STATUS_STALL_REC_BITS | USB_SIE_STATUS_RX_OVERFLOW_BITS |
                            USB_SIE_STATUS_CRC_ERROR_BITS | USB_SIE_STATUS_BIT_STUFF_ERROR_BITS;
    const uint32_t result = errors | USB_SIE_STATUS_NAK_REC_BITS | USB_SIE_STATUS_TRANS_COMPLETE_BITS;
    irq_set_enabled(USBCTRL_IRQ, false);
    if (epx->state == EPSTATE_ACTIVE || usb_hw->ints) {
        irq_set_enabled(USBCTRL_IRQ, true);
        return -2;
    }
    const uint32_t ctrl = usbh_dpram->epx_ctrl, prev = usb_hw->dev_addr_ctrl, nak = usb_hw->nak_poll;
    volatile uint8_t* mem = (volatile uint8_t*)usbh_dpram + ISO_OFFSET;
    usb_hw->nak_poll = (nak & ~USB_NAK_POLL_DELAY_FS_BITS) | USB_NAK_POLL_DELAY_FS_BITS;
    usb_hw_clear->sie_status = result;
    usbh_dpram->epx_ctrl = EP_CTRL_ENABLE_BITS | EP_CTRL_INTERRUPT_PER_BUFFER |
                           (TUSB_XFER_BULK << EP_CTRL_BUFFER_TYPE_LSB) | ISO_OFFSET;
    usb_hw->dev_addr_ctrl = addr | (1u << USB_ADDR_ENDP_ENDPOINT_LSB);
    uint32_t buf = 32 | USB_BUF_CTRL_LAST | key_pid;
    usbh_dpram->epx_buf_ctrl = buf;
    busy_wait_at_least_cycles(12);
    usbh_dpram->epx_buf_ctrl = buf | USB_BUF_CTRL_AVAIL;
    uint32_t start = time_us_32();
    sie_start_xfer(false, true, false);
    while (!(usb_hw->sie_status & result) && time_us_32() - start < 100)
        tight_loop_contents();
    uint32_t status = usb_hw->sie_status;
    if (!(status & USB_SIE_STATUS_TRANS_COMPLETE_BITS))
        sie_stop_xfer();
    *arrival = time_us_32();
    status |= usb_hw->sie_status;
    int n = -1;
    if (!(status & errors)) {
        uint32_t data = usbh_dpram->epx_buf_ctrl;
        if ((data & USB_BUF_CTRL_FULL) && (data & USB_BUF_CTRL_LEN_MASK) <= 32) {
            key_pid ^= USB_BUF_CTRL_DATA1_PID;
            n = data & USB_BUF_CTRL_LEN_MASK;
            for (int i = 0; i < n; i++)
                dst[i] = mem[i];
        } else if (status & USB_SIE_STATUS_NAK_REC_BITS)
            n = 0;
    }
    usb_hw->sie_ctrl = SIE_CTRL_BASE | USB_SIE_CTRL_SOF_EN_BITS;
    usbh_dpram->epx_buf_ctrl = 0;
    usb_hw_clear->buf_status = 1;
    usb_hw_clear->sie_status = result;
    usbh_dpram->epx_ctrl = ctrl;
    usb_hw->dev_addr_ctrl = prev;
    usb_hw->nak_poll = nak;
    irq_set_enabled(USBCTRL_IRQ, true);
    return n;
}
