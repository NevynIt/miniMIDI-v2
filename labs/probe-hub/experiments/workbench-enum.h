// Included in the private copy of TinyUSB 0.21 usbh.c after enum_delay_async.
// TinyUSB serializes enumeration. Only a new attach event resets this budget.
static uint8_t port_restarts;
static volatile uint32_t enum_retry_count;   // Boot totals, observable over SWD.
static volatile uint32_t enum_retry_stages;  // Bit index is the pending enum state.

static bool workbench_retry_discovery(const tuh_xfer_t *xfer) {
  const tuh_bus_info_t *bus = &_usbh_data.dev0_bus;
  const uint8_t addr = xfer->daddr;
  if (addr != _usbh_data.enumerating_daddr || !bus->hub_port ||
      !tuh_mounted(bus->hub_addr) || _usbh_data.call_after.func ||
      _usbh_data.ctrl_xfer_info.failed_count != USBH_CONTROL_RETRY_MAX) {
    return false;
  }

  // Before SET_ADDRESS there is no device slot. While awaiting its status
  // the host has reserved a slot but the peer may already have moved.
  const tusb_control_request_t *req = xfer->setup;
  const uintptr_t state = xfer->user_data;
  uint8_t slot = addr;
  if (addr == 0 && state == ENUM_GET_DEVICE_DESC && req->bRequest == TUSB_REQ_SET_ADDRESS) {
    slot = (uint8_t)tu_le16toh(req->wValue);
    if (!slot) return false;
  } else if (req->bRequest != TUSB_REQ_GET_DESCRIPTOR ||
             (addr == 0 ? state != ENUM_SET_ADDR
                        : state < ENUM_GET_STRING_LANGUAGE_ID_LEN || state > ENUM_SET_CONFIG)) {
    return false;
  }

  // Only release the unfinished slot on this exact port. No class driver
  // has opened yet. Drop stale requests even when out of retries.
  usbh_device_t *dev = get_device(slot);
  if (slot && (!dev || !dev->connected || dev->configured || dev->addressed != (addr != 0) ||
               dev->bus_info.rhport != bus->rhport ||
               dev->bus_info.hub_addr != bus->hub_addr ||
               dev->bus_info.hub_port != bus->hub_port)) {
    return false;
  }
  usbh_device_close(bus->rhport, addr);
  if (dev) clear_device(dev);
  if (port_restarts >= 2) return false;

  // Resume the normal hub connection check, port reset and descriptor reads.
  _usbh_data.enumerating_daddr = 0;
  ++port_restarts;
  ++enum_retry_count;
  enum_retry_stages |= TU_BIT(state);
  return usbh_defer_func_ms_async(ENUM_DEBOUNCING_DELAY_MS, enum_delay_async,
                                  ENUM_AFTER_DEBOUNCING_DELAY);
}
